"""One explicit Blender local-scale branch -> NativeArtPoseScale draft.
Component semantics only; not admitted by current player-only Project parser.
"""
import bpy,sys,math
from pathlib import Path
from mathutils import Matrix,Vector
try:
    from . import fate_artist_generic_motion_handoff as M
except ImportError:
    import fate_artist_generic_motion_handoff as M
H=M.H;need=H.expect;I=H.I;EPS=H.EPS_REST
SCHEMA="fate.artist.generic-display-scale.v1"

def scale_plan(doc,base,motion,w):
    need(type(doc)is dict and set(doc)=={"schema","root_id","protected_bone_ids","physics"}and doc["schema"]==SCHEMA and doc["physics"]=="none","Explicit display-only scale plan, no physics")
    root=doc["root_id"];protect=doc["protected_bone_ids"];bones=w["bones"]
    need(H.clean_id(root)and root in bones and bones[root]["parent_id"] is not None,"Explicit named non-root deform bone")
    need(root in motion["track_ids"],"Scale branch must be explicitly selected by the reviewed underlying motion")
    need(type(protect)is list and all(H.clean_id(x)and x in bones for x in protect)and len(set(protect))==len(protect),"Explicit unique protected bone IDs")
    branch={root}
    while True:
        next_=branch|{k for k,b in bones.items()if b["parent_id"]in branch}
        if next_==branch:break
        branch=next_
    need(not branch&set(protect),"Scale branch overlaps an explicit protected bone")
    return bones[root]["bone"],{bones[k]["bone"]for k in branch},{bones[k]["bone"]for k in protect}

def set_frame(f):
    bpy.context.scene.frame_set(int(f),subframe=f-int(f));bpy.context.view_layer.update()

def sample_frames(motion):
    fr=motion["frames"];out=[]
    for i,f in enumerate(fr):
        out.append((float(f),i,i))
        if i+1<len(fr):out.append(((f+fr[i+1])*.5,i,i+1))
    return out

def real_rows(rig,mesh,w,affine):
    dg=bpy.context.evaluated_depsgraph_get();r=rig.evaluated_get(dg);m=mesh.evaluated_get(dg)
    need(H.matrix_close(r.matrix_world,I,1e-7)and H.matrix_close(m.matrix_world,I,1e-7),"Actual identity-space owner")
    rows={b.name:H.rows(H.C@b.matrix)for b in r.pose.bones}
    need(set(rows)=={b["bone"]for b in w["bones"].values()},"Actual deform graph changed")
    for a in rows.values():
        mat=Matrix(a)
        need(H.finite(x for row in a for x in row)and H.near(a[3],(0,0,0,1),EPS)and mat.to_3x3().determinant()>1e-6 and (affine or H.rigid(mat)),"Finite positive actual posed transform")
    need(len(m.data.vertices)==len(w["source_vertex_rows"]),"Actual source skin vertex count changed")
    skin=[H.vec3(v.co)for v in m.data.vertices];need(all(H.finite(v)for v in skin),"Nonfinite actual skin")
    return r,rows,skin

def independent_skin(rows,w):
    palette={k:M.mul(rows[b["bone"]],b["native_inverse_bind"])for k,b in w["bones"].items()}
    return [[sum(weight*sum(palette[k][i][j]*(*v["pos"],1)[j]for j in range(4))for k,weight in v["weights"].items())for i in range(3)]for v in w["source_vertex_rows"]]

def skin_delta(a,b):
    need(len(a)==len(b)and len(a)>0,"Actual skin count changed")
    return max(abs(x-y)for p,q in zip(a,b)for x,y in zip(p,q))

def matrix_delta(a,b):
    need(set(a)==set(b),"Actual bone names changed")
    return max(M.err(a[n],b[n])for n in a)

def display_formula(rows,root,branch,scale):
    # NativeArtPoseScale applies W diag(s) W^-1 to the entire branch:
    # retain pivot and transform descendant translations and basis vectors.
    a=rows[root];w=Matrix(a);need(H.rigid(w),"Underlying branch root must be rigid")
    inv=H.rows(w.inverted());diag=((scale[0],0,0,0),(0,scale[1],0,0),(0,0,scale[2],0),(0,0,0,1))
    transform=M.mul(M.mul(a,diag),inv)
    return {n:M.mul(transform,row)if n in branch else row for n,row in rows.items()}

def scale_curves(rig,motion,root):
    ad=rig.animation_data
    need(ad and ad.action and ad.action.name==motion["action"]and not ad.drivers and not ad.nla_tracks and ad.action_blend_type=="REPLACE"and ad.action_influence==1,"Exactly one explicit scaled Action")
    path=rig.pose.bones[root].path_from_id("scale");parts={}
    fr=motion["frames"];ac=ad.action
    for c in ac.fcurves:
        if c.data_path!=path:continue
        need(0<=c.array_index<3 and c.array_index not in parts and not c.mute and not c.modifiers and c.extrapolation=="CONSTANT","Exactly 3 explicit scale curves")
        pts=list(c.keyframe_points)
        need(len(pts)==len(fr)and all(p.interpolation=="LINEAR"and H.finite(p.co)and float(p.co.x)==f for p,f in zip(pts,fr)),"Exact LINEAR scale key clock")
        parts[c.array_index]=(c,[float(p.co.y)for p in pts])
    need(set(parts)=={0,1,2},"Actual complete root XYZ scale curves")
    keys=[tuple(parts[c][1][j]for c in range(3))for j in range(len(fr))]
    need(all(H.finite(v)and min(v)>=.75 and max(v)<=1.25 for v in keys),"Existing component positive scale bounds .75..1.25")
    need(keys[0]==keys[-1]==(1.,1.,1.)and any(v!=(1.,1.,1.)for v in keys),"Explicit neutral loop endpoints and nontrivial scale")
    return keys,[parts[i][0]for i in range(3)]

def owners(base,w):
    rig=bpy.data.objects.get(base["rig_object"]);mesh=bpy.data.objects.get(base["mesh_object"])
    need(rig and mesh and rig.type=="ARMATURE"and mesh.type=="MESH"and rig.mode==mesh.mode=="OBJECT","Actual reviewed local deform and mesh")
    need(not rig.constraints and not rig.data.animation_data and not mesh.constraints and not mesh.animation_data and not mesh.data.animation_data and not(mesh.data.shape_keys and mesh.data.shape_keys.animation_data)and not any(b.constraints for b in rig.pose.bones),"No unresolved object/pose/data constraints or animation")
    need(H.matrix_close(rig.matrix_world,I,1e-7)and H.matrix_close(mesh.matrix_world,I,1e-7),"Identity owner transforms")
    need(bpy.context.scene.rigidbody_world is None,"No source physics simulation")
    for o in bpy.context.scene.objects:
        need(not o.rigid_body and not o.rigid_body_constraint and not o.particle_systems,"No source physics objects")
        if o not in (rig,mesh):
            need(not o.animation_data and not o.constraints and not o.modifiers and not getattr(o.data,"animation_data",None)and (o.type!="ARMATURE"or not any(p.constraints for p in o.pose.bones)),"No other animated/constrained dependencies")
    return rig,mesh

def collect_baseline(base,w,motion):
    rig,mesh=owners(base,w);out=[]
    for f,j,k in sample_frames(motion):
        set_frame(f);_,rows,skin=real_rows(rig,mesh,w,False)
        out.append({"frame":f,"world_rows":rows,"skin_rows":skin})
    return out

def scaled_loaded(base,w,raw,proof,motion,doc,baseline,prior_motion,prior_receipt):
    root,branch,protect=scale_plan(doc,base,motion,w)
    rig,mesh=owners(base,w)
    need(all(rig.data.bones[n].inherit_scale=="FULL"for n in branch),"Branch must explicitly use Blender FULL inherited scale")
    sc=bpy.context.scene;fr=motion["frames"];fps=motion["fps"]
    need(sc.render.fps==fps and sc.render.fps_base==1 and sc.frame_start==fr[0]and sc.frame_end==fr[-1]and sc.frame_current in fr and sc.frame_subframe==0,"Exact scale clock")
    keys,curves=scale_curves(rig,motion,root)
    before={b.name:b.matrix_basis.copy()for b in rig.pose.bones};set_frame(sc.frame_current)
    need(all(H.matrix_close(before[b.name],b.matrix_basis,1e-6)for b in rig.pose.bones),"Observable unkeyed source edit")
    samples=[];fkmax=0.;skinmax=0.;seen_affine=False;seen_skin=False
    outside_skin=[i for i,v in enumerate(w["source_vertex_rows"])if all(w["bones"][k]["bone"]not in branch for k in v["weights"])]
    need(outside_skin and len(outside_skin)<len(w["source_vertex_rows"]),"Meaningful independent related and unrelated skin rows")
    need(len(baseline)*len(w["source_vertex_rows"])<=100000 and len(baseline)*len(w["bones"])<=20000,"Bounded actual sample budget")
    for (f,j,k),old in zip(sample_frames(motion),baseline,strict=True):
        need(old["frame"]==f,"Underlying sample clock changed")
        set_frame(f);er,rows,skin=real_rows(rig,mesh,w,True)
        scale=keys[j]if j==k else tuple((x+y)*.5 for x,y in zip(keys[j],keys[k]))
        for b in er.pose.bones:
            need(H.near(b.location,(0,0,0),1e-7)and H.near(b.scale,scale if b.name==root else (1,1,1),1e-7),"Unexpected actual local T/S")
            # Actual local basis may be R@diag(scale) only, not local shear.
            mat=b.matrix_basis;rot=mat.to_3x3()
            want=scale if b.name==root else (1,1,1)
            need(H.near(mat.translation,(0,0,0),EPS)and abs(rot.determinant()-math.prod(want))<=EPS and H.near([rot.col[n].length for n in range(3)],want,EPS)and all(abs(rot.col[i].dot(rot.col[j]))<=EPS for i in range(3)for j in range(i)),"Unexpected local shear/nonrigid basis")
        expected=display_formula(old["world_rows"],root,branch,scale)
        d=matrix_delta(rows,expected);need(d<=EPS,"Actual Blender inherited scale differs from NativeArtPoseScale formula");fkmax=max(fkmax,d)
        e=skin_delta(skin,independent_skin(expected,w));need(e<=EPS,"Actual Blender evaluated skin differs from independent scaled LBS");skinmax=max(skinmax,e)
        need(all(rows[n]==old["world_rows"][n]for n in rows if n not in branch)and all(skin[i]==old["skin_rows"][i]for i in outside_skin),"Actual unrelated branch/skin changed")
        need(H.near([rows[root][i][3]for i in range(3)],[old["world_rows"][root][i][3]for i in range(3)],EPS),"Scale pivot moved")
        if scale!=(1.,1.,1.):
            seen_skin|=skin_delta(skin,old["skin_rows"])>1e-5
            seen_affine|=any(abs(Matrix(rows[n]).to_3x3().col[i].dot(Matrix(rows[n]).to_3x3().col[j]))>1e-4 for n in branch-{root}for i in range(3)for j in range(i))
        samples.append({"frame":f,"phase":H.f32((f-fr[0])/(fr[-1]-fr[0])),"source_scale":scale,"unscaled_world_rows":old["world_rows"],"actual_scaled_world_rows":rows,"formula_world_rows":expected,"unscaled_skin_rows":old["skin_rows"],"actual_scaled_skin_rows":skin,"matrix_delta":d,"skin_delta":e})
    need(seen_skin,"Scale caused no meaningful skin change")
    need(samples[0]["actual_scaled_world_rows"]==samples[-1]["actual_scaled_world_rows"]and samples[0]["actual_scaled_skin_rows"]==samples[-1]["actual_scaled_skin_rows"],"Actual scale loop endpoint changed")
    # Remove just the explicitly reviewed scale channel in isolated memory,
    # then require the unchanged *existing* rotation-only handoff validators.
    ac=rig.animation_data.action
    for c in curves:ac.fcurves.remove(c)
    rig.pose.bones[root].scale=(1,1,1);set_frame(fr[0])
    result,receipt=M.review_loaded(base,w,raw,proof,motion)
    need(H.canonical(result)==prior_motion and all(prior_receipt[k]==v for k,v in receipt.items()),"Scaled source underlying rotation/neutral differs from exact reviewed Action")
    track={"node":root,"interpolation":"linear","keys":[[H.f32((f-fr[0])/(fr[-1]-fr[0])),*s]for f,s in zip(fr,keys)]}
    return track,{"samples":samples,"source_fk_max_delta":fkmax,"source_skin_max_delta":skinmax,"actual_descendant_world_affine_observed":seen_affine,"unrelated_skin_vertex_count":len(outside_skin),"branch":sorted(branch),"protected":sorted(protect)}

def review(args):
    # Exact neutral and exact prior canonical rotation stage, plus a new
    # separately authored source with solely the explicit root scale curves.
    base,bs,bp,ps,stage,rs,baked,as_,mp,ms,prior_dir,prs,scaled,ss,dp,ds=args
    b,w,raw,proof=M.load_neutral(base,bs,bp,ps,stage,rs)
    prior=Path(prior_dir);rb=H.read(prior/"receipt.json",1024*1024);H.exact(rb,prs);pr=H.document(rb)
    motion_bytes=H.read(prior/"motion.json",1024*1024);H.exact(motion_bytes,pr["motion_json_sha256"])
    result,receipt=M.review(args[:10]);need(H.canonical(receipt)==rb and H.canonical(result)==motion_bytes,"Exact prior rotation Action review")
    motion=H.document(H.read(mp,1024*1024));H.exact(H.read(scaled,512*1024*1024),ss)
    docraw=H.read(dp,1024*1024);H.exact(docraw,ds);doc=H.document(docraw)
    bpy.ops.wm.open_mainfile(filepath=str(baked),use_scripts=False);bpy.context.view_layer.update()
    _,branch,_=scale_plan(doc,b,motion,w);rig,_=owners(b,w)
    need(all(rig.data.bones[n].inherit_scale=="FULL"for n in branch),"Underlying branch must already use FULL inheritance")
    baseline=collect_baseline(b,w,motion)
    bpy.ops.wm.open_mainfile(filepath=str(scaled),use_scripts=False);bpy.context.view_layer.update()
    track,p=scaled_loaded(b,w,raw,proof,motion,doc,baseline,motion_bytes,pr)
    for path,limit,digest in ((base,512*1024*1024,bs),(bp,1024*1024,ps),(Path(stage)/"receipt.json",1024*1024,rs),(Path(stage)/"character.glb",64*1024*1024,proof["glb_sha256"]),(baked,512*1024*1024,as_),(mp,1024*1024,ms),(prior/"receipt.json",1024*1024,prs),(prior/"motion.json",1024*1024,pr["motion_json_sha256"]),(scaled,512*1024*1024,ss),(dp,1024*1024,ds)):H.exact(H.read(path,limit),digest)
    return {"schema":SCHEMA,"component_track_draft":track,"neutral_blend_sha256":bs,"neutral_plan_sha256":ps,"neutral_stage_receipt_sha256":rs,"neutral_glb_sha256":proof["glb_sha256"],"underlying_rotation_blend_sha256":as_,"underlying_motion_plan_sha256":ms,"underlying_motion_receipt_sha256":prs,"underlying_motion_sha256":pr["motion_json_sha256"],"scaled_source_sha256":ss,"display_plan_sha256":ds,"source_files_unchanged":True,"native_component_tested":False,"project_admitted":False,"runtime_signed":False,"art_accepted":False,"physics":"none","scope":"actual keys and midpoints, full-inherit single display branch",**p}

def main():
    a=sys.argv[sys.argv.index("--")+1:]
    need(bpy.app.background,"Isolated background display-scale review")
    if len(a)==18 and a[0]=="review":H.write_new(a[17],review(a[1:17]))
    elif len(a)==20 and a[0]=="cold":
        old=H.read(a[17],64*1024*1024);H.exact(old,a[18]);r=review(a[1:17]);need(H.canonical(r)==old,"Independent cold display-scale review differs");H.write_new(a[19],{"exact_cold_review":True,"receipt_sha256":a[18]})
    else:raise ValueError("review 16 inputs + NEW_RECEIPT; cold 16 inputs + RECEIPT SHA NEW_JSON")
if __name__=="__main__":main()
