"""Explicit generic artist COPY_ROTATION control bake, rotation-only stage1.
No automatic rig/retarget/constraint discovery, native signing or source save.
"""
import bpy,sys,math
from pathlib import Path
from mathutils import Matrix,Quaternion,Vector
try:
    from . import fate_artist_generic_motion_handoff as M
except ImportError:
    import fate_artist_generic_motion_handoff as M
H=M.H;need=H.expect;I=H.I;EPS=H.EPS_REST
SCHEMA="fate.artist.generic-control-bake.v1"

def plan_validate(doc,base):
    need(type(doc)is dict and set(doc)=={"schema","motion","controller","pairs"}and doc["schema"]==SCHEMA,"Explicit control bake plan")
    names,times=M.motion_plan(doc["motion"],base)
    need(doc["controller"] in base["excluded_control_objects"],"Controller must be an explicitly excluded armature")
    pairs=doc["pairs"]
    need(type(pairs)is list and len(pairs)==len(names)and all(type(p)is dict and set(p)=={"deform","control"}and H.name(p["deform"])and H.name(p["control"])for p in pairs),"Explicit complete control ownership")
    need([p["deform"]for p in pairs]==names and len({p["control"]for p in pairs})==len(names),"Exact ordered unique deform/control pairs")
    return names,times,{p["deform"]:p["control"]for p in pairs}

def no_animation(o):
    return o is None or not getattr(o,"animation_data",None)

def get_owners(base,doc,w):
    names,times,pairs=plan_validate(doc,base)
    rig=bpy.data.objects.get(base["rig_object"]);mesh=bpy.data.objects.get(base["mesh_object"]);ctl=bpy.data.objects.get(doc["controller"])
    need(rig and mesh and ctl and rig.type==ctl.type=="ARMATURE"and mesh.type=="MESH"and all(o.mode=="OBJECT"and not o.library and not o.data.library for o in (rig,mesh,ctl)),"Actual independent local control/deform/skin objects")
    need(ctl.data!=rig.data and ctl.data.users==1 and not ctl.parent and not ctl.constraints and not ctl.modifiers and no_animation(ctl.data)and H.matrix_close(ctl.matrix_world,I,1e-7),"Controller must be separate identity-space unconstrained local armature")
    need(not rig.parent and mesh.parent==rig and H.matrix_close(rig.matrix_world,I,1e-7)and H.matrix_close(mesh.matrix_world,I,1e-7),"Exact identity-space deform/mesh owners")
    need(not rig.constraints and no_animation(rig)and no_animation(rig.data)and not mesh.constraints and no_animation(mesh)and no_animation(mesh.data)and no_animation(mesh.data.shape_keys),"No hidden deform/object/data/morph animation")
    need(set(rig.pose.bones.keys())=={b["bone"]for b in w["bones"].values()},"Exact reviewed deform graph")
    need(set(ctl.pose.bones.keys())==set(pairs.values()),"Controller graph must consist of explicitly selected root control bones")
    # No other active scene dependencies. Other base-plan excluded controls may
    # remain inert; this first slice does not support indirect driver graphs.
    for o in bpy.context.scene.objects:
        if o not in (rig,mesh,ctl):
            need(not o.constraints and no_animation(o)and no_animation(o.data)and (o.type!="ARMATURE"or not any(p.constraints for p in o.pose.bones)),"Unexpected animated/constrained scene dependency")
    for b in ctl.pose.bones:
        need(not b.parent and not b.bone.use_deform and b.bone.bbone_segments==1 and not b.constraints and H.rigid(b.bone.matrix_local),"Controller bones must be independent nondeforming rigid roots")
    for b in rig.pose.bones:
        need(H.matrix_close(b.matrix_basis,I,1e-7),"Deform source has unbaked basis edit")
        if b.name not in pairs:need(not b.constraints,"Unexpected constraint outside selected semantic branch");continue
        need(len(b.constraints)==1,"Exactly one explicitly owned deform constraint")
        c=b.constraints[0];t=ctl.pose.bones[pairs[b.name]]
        need(c.type=="COPY_ROTATION"and c.target==ctl and c.subtarget==t.name,"Exact owned COPY_ROTATION target required")
        need(c.owner_space==c.target_space=="LOCAL"and c.mix_mode=="REPLACE"and c.use_x and c.use_y and c.use_z and not(c.invert_x or c.invert_y or c.invert_z)and not c.mute and c.influence==1 and not getattr(c,"use_offset",False),"Only full XYZ LOCAL/LOCAL REPLACE rotation")
        need(H.matrix_close(b.bone.matrix_local.to_3x3().to_4x4(),t.bone.matrix_local.to_3x3().to_4x4()),"Explicit matching control/deform rest orientation required")
    return rig,mesh,ctl,pairs,names,times

def samples_for(doc):
    fr=doc["motion"]["frames"];fps=doc["motion"]["fps"]
    slots=[]
    for j,f in enumerate(fr):
        slots.append((float(f),j,j,0.))
        if j+1<len(fr):slots.append(((f+fr[j+1])*.5,j,j+1,.5))
    return [(f,H.f32((f-fr[0])/fps),j,k,a)for f,j,k,a in slots]

def set_frame(f):
    scene=bpy.context.scene;scene.frame_set(int(f),subframe=f-int(f));bpy.context.view_layer.update()

def eval_sample(rig,mesh,w):
    dg=bpy.context.evaluated_depsgraph_get();er=rig.evaluated_get(dg);em=mesh.evaluated_get(dg)
    need(H.matrix_close(er.matrix_world,I,1e-7)and H.matrix_close(em.matrix_world,I,1e-7),"Evaluated object transform changed")
    rows={b.name:H.rows(H.C@b.matrix)for b in er.pose.bones}
    need(set(rows)=={b["bone"]for b in w["bones"].values()}and all(H.rigid(Matrix(m))for m in rows.values()),"Finite actual rigid posed matrices")
    need(len(em.data.vertices)==len(w["source_vertex_rows"]),"Actual evaluated skin vertex count changed")
    vals=[H.vec3(v.co)for v in em.data.vertices];need(all(H.finite(v)for v in vals),"Nonfinite real evaluated skin")
    # Independent linear skin from each original reviewed native point, inverse
    # bind and evaluated actual world. No sampling shader or built-in skin call.
    byid={k:Matrix(rows[b["bone"]])@Matrix(b["native_inverse_bind"])for k,b in w["bones"].items()}
    e=0.
    for row,actual in zip(w["source_vertex_rows"],vals):
        src=Vector((*row["pos"],1.));v=[sum(weight*float((byid[k]@src)[i])for k,weight in row["weights"].items())for i in range(3)]
        e=max(e,max(abs(a-b)for a,b in zip(v,actual)))
    need(e<=EPS,"Actual Blender LBS differs from explicit independent bind/weights")
    return er,rows,vals,e

def matrix_delta(a,b):
    need(set(a)==set(b),"Actual pose name set changed")
    return max(M.err(a[k],b[k])for k in a)

def source_loaded(base,w,raw,proof,doc):
    rig,mesh,ctl,pairs,names,times=get_owners(base,doc,w)
    d=doc["motion"];scene=bpy.context.scene;fr=d["frames"];fps=d["fps"]
    need(scene.render.fps==fps and scene.render.fps_base==1 and scene.frame_start==fr[0]and scene.frame_end==fr[-1]and scene.frame_current in fr and scene.frame_subframe==0,"Exact source control clock")
    cn=[pairs[n]for n in names];src=M.action_rows(ctl,d,cn)
    old={b.name:b.matrix_basis.copy()for b in ctl.pose.bones};set_frame(scene.frame_current)
    need(all(H.matrix_close(old[b.name],b.matrix_basis,1e-6)for b in ctl.pose.bones),"Observable unkeyed control pose edit")
    need(len(w["source_vertex_rows"])*len(samples_for(doc))<=100000 and len(w["bones"])*len(samples_for(doc))<=20000,"Bounded actual sample budget")
    keyseq={n:[]for n in names};frames=[];fkmax=0.;skinmax=0.
    byname={v["bone"]:v for v in w["bones"].values()}
    for f,t,j,k,a in samples_for(doc):
        set_frame(f);er,rows,skin,se=eval_sample(rig,mesh,w);skinmax=max(skinmax,se)
        ec=ctl.evaluated_get(bpy.context.evaluated_depsgraph_get());qsample={}
        for n,cname in pairs.items():
            cb=ec.pose.bones[cname];b=er.pose.bones[n];c=b.constraints[0]
            need(c.is_valid and H.near(cb.location,(0,0,0),1e-7)and H.near(cb.scale,(1,1,1),1e-7),"Actual constraint invalid or controller T/S")
            expected=src[cname][j]if j==k else M.nlerp(src[cname][j],src[cname][k],a)
            M.check_matrix(cb.matrix_basis,M.qmat(expected,(0,0,0)),"Actual control quaternion basis")
            # Blender real relative pose vs corresponding exact rest relative
            # (not the control FCurve values themselves).
            posed=b.parent.matrix.inverted()@b.matrix if b.parent else b.matrix
            rest=b.bone.parent.matrix_local.inverted()@b.bone.matrix_local if b.bone.parent else b.bone.matrix_local
            qbasis=rest.inverted()@posed
            need(H.rigid(qbasis)and H.near(qbasis.translation,(0,0,0),EPS),"Control produces nonrigid/T/S local deformation")
            q=M.qxyzw(qbasis)
            # Rotation same as explicit COPY_ROTATION local target. Choose
            # quaternion sign against authored target; no hemisphere guessing.
            if M.dot(q,expected)<0:q=tuple(-x for x in q)
            M.check_matrix(qbasis,M.qmat(expected,(0,0,0)),"Actual local control/deform rotation differs")
            qsample[n]=q
            if j==k:keyseq[n].append(q)
        # Independent native-space FK with original exact rest world matrices
        # and actual derived basis, including every unselected sibling.
        worlds={}
        for n in byname:
            path=[];seen=set();v=n
            while v not in worlds:
                need(v not in seen,"Original reviewed deform graph cycle");seen.add(v);path.append(v)
                pid=byname[v]["parent_id"]
                if not pid:break
                v=w["bones"][pid]["bone"]
            for v in reversed(path):
                b=byname[v];r=Matrix(b["native_rest_world"]);pid=b["parent_id"]
                p=w["bones"][pid]if pid else None
                m=Matrix(p["native_rest_world"]).inverted()@r if p else r
                local=M.mul(H.rows(m),M.qmat(qsample.get(v,(0.,0.,0.,1.)),(0,0,0)))
                worlds[v]=M.mul(worlds[p["bone"]],local)if p else local
        e=matrix_delta(rows,worlds);need(e<=EPS,"Actual complete deform FK differs from explicit original rest plus control-local rotations");fkmax=max(fkmax,e)
        frames.append({"frame":f,"seconds":t,"world_rows":rows,"skin_rows":skin})
    for n in names:
        need(len(keyseq[n])==len(fr)and all(M.dot(x,y)>0 for x,y in zip(keyseq[n],keyseq[n][1:])),"Actual baked quaternion sign/clock unsupported")
        need(src[pairs[n]][0]==src[pairs[n]][-1]and keyseq[n][0]==keyseq[n][-1],"Evaluated source loop endpoint differs")
    need(frames[0]["world_rows"]==frames[-1]["world_rows"]and frames[0]["skin_rows"]==frames[-1]["skin_rows"],"Actual full source loop endpoint differs")
    # Clear only this unsaved control source memory to prove exact unchanged
    # reviewed neutral deform topology/UV/morph/weights/rest. No source save.
    ctl.animation_data_clear()
    for b in ctl.pose.bones:b.matrix_basis=I
    for b in rig.pose.bones:
        for c in list(b.constraints):b.constraints.remove(c)
        b.matrix_basis=I
    set_frame(fr[0]);_,_,after,tris=H.capture(base)
    need(H.digest(after)==H.digest(w)and H.verify_export(raw,after,tris)==proof,"Controlled source differs from reviewed neutral deform asset")
    return keyseq,frames,{"source_fk_max_delta":fkmax,"source_skin_max_delta":skinmax}

def inputs(args):
    base,bs,bp,ps,neutral,rs,control,cs,plan,ds=args
    b,w,raw,proof=M.load_neutral(base,bs,bp,ps,neutral,rs)
    H.exact(H.read(control,512*1024*1024),cs);dr=H.read(plan,1024*1024);H.exact(dr,ds);doc=H.document(dr)
    plan_validate(doc,b);bpy.ops.wm.open_mainfile(filepath=str(control),use_scripts=False);bpy.context.view_layer.update()
    q,s,metrics=source_loaded(b,w,raw,proof,doc)
    return b,w,raw,proof,doc,q,s,metrics

def exact_inputs(args,proof):
    base,bs,bp,ps,neutral,rs,control,cs,plan,ds=args
    for p,l,d in ((base,512*1024*1024,bs),(bp,1024*1024,ps),(Path(neutral)/"receipt.json",1024*1024,rs),(Path(neutral)/"character.glb",64*1024*1024,proof["glb_sha256"]),(control,512*1024*1024,cs),(plan,1024*1024,ds)):H.exact(H.read(p,l),d)

def bake_new(args,base,doc,q,out):
    bpy.ops.wm.open_mainfile(filepath=str(args[0]),use_scripts=False);bpy.context.view_layer.update()
    rig=bpy.data.objects[base["rig_object"]];scene=bpy.context.scene;d=doc["motion"];fr=d["frames"]
    scene.render.fps=d["fps"];scene.render.fps_base=1;scene.frame_start=fr[0];scene.frame_end=fr[-1]
    need(not rig.animation_data,"Neutral bake source must remain unanimated")
    rig.animation_data_create();ac=bpy.data.actions.new(d["action"]);need(ac.name==d["action"],"Baked action name collision");rig.animation_data.action=ac
    for n in q:rig.pose.bones[n].rotation_mode="QUATERNION"
    for j,f in enumerate(fr):
        set_frame(f)
        for n,seq in q.items():
            b=rig.pose.bones[n];x,y,z,qw=seq[j];b.rotation_quaternion=Quaternion((qw,x,y,z))
            need(b.keyframe_insert(data_path="rotation_quaternion",frame=f,group=n),"Actual Blender baked key insertion")
    for fc in ac.fcurves:
        fc.extrapolation="CONSTANT"
        for k in fc.keyframe_points:k.interpolation="LINEAR"
    set_frame(fr[0]);bpy.context.preferences.filepaths.save_version=0
    need(not out.exists(),"Fresh bake copy")
    need(bpy.ops.wm.save_as_mainfile(filepath=str(out))=={"FINISHED"},"Save new baked Action copy")

def compare_baked(base,w,doc,source,baked):
    bpy.ops.wm.open_mainfile(filepath=str(baked),use_scripts=False);bpy.context.view_layer.update()
    rig=bpy.data.objects[base["rig_object"]];mesh=bpy.data.objects[base["mesh_object"]]
    fm=0.;sm=0.;samples=[]
    for s in source:
        set_frame(s["frame"]);_,rows,vals,_=eval_sample(rig,mesh,w)
        d=matrix_delta(s["world_rows"],rows);v=max(abs(a-b)for x,y in zip(s["skin_rows"],vals)for a,b in zip(x,y))
        need(d<=EPS and v<=EPS,"Baked actual deform/skin differs from control evaluated source")
        fm=max(fm,d);sm=max(sm,v)
        samples.append({"frame":s["frame"],"seconds":s["seconds"],"source_world_rows":s["world_rows"],"baked_world_rows":rows,"source_skin_rows":s["skin_rows"],"baked_skin_rows":vals,"matrix_delta":d,"skin_delta":v})
    return {"baked_fk_max_delta":fm,"baked_skin_max_delta":sm,"samples":samples}

def review_result(args,out,data,create):
    base,w,raw,proof,doc,q,source,metrics=data
    baked=out/"baked.blend";mp=out/"motion-plan.json"
    if create:
        bake_new(args,base,doc,q,baked);H.write_new(mp,doc["motion"])
    need(H.read(mp,1024*1024)==H.canonical(doc["motion"]),"Baked motion plan differs")
    bs=H.sha(H.read(baked,512*1024*1024));ps=H.digest(doc["motion"])
    margs=args[:6]+[baked,bs,mp,ps]
    if create:mr=M.stage(margs,out/"unsigned")
    else:
        result,mr=M.review(margs)
        need(H.read(out/"unsigned"/"receipt.json",1024*1024)==H.canonical(mr)and H.read(out/"unsigned"/"motion.json",4*1024*1024)==H.canonical(result),"Cold canonical motion review differs")
    compare=compare_baked(base,w,doc,source,baked)
    exact_inputs(args,proof)
    H.exact(H.read(baked,512*1024*1024),bs);H.exact(H.read(mp,1024*1024),ps)
    return {"schema":SCHEMA,"control_source_sha256":args[7],"control_plan_sha256":args[9],"neutral_source_sha256":args[1],"neutral_plan_sha256":args[3],"neutral_stage_receipt_sha256":args[5],"neutral_glb_sha256":proof["glb_sha256"],"baked_source_sha256":bs,"baked_motion_plan_sha256":ps,"unsigned_motion_receipt_sha256":H.digest(mr),"unsigned_motion_json_sha256":mr["motion_json_sha256"],"source_files_unchanged":True,"reviewed_sample_scope":"authored keys and midpoints only","runtime_signed":False,"art_accepted":False,**metrics,**compare}

def stage(args,out):
    out=Path(out);need(bpy.app.background and out.parent.is_dir()and not out.exists(),"Fresh isolated background bake output")
    data=inputs(args);out.mkdir();r=review_result(args,out,data,True);H.write_new(out/"receipt.json",r);return r

def cold(args,out,rs,new):
    out=Path(out);rb=H.read(out/"receipt.json",64*1024*1024);H.exact(rb,rs)
    data=inputs(args);r=review_result(args,out,data,False)
    need(H.canonical(r)==rb,"Cold actual control-to-baked pose witness differs")
    H.write_new(new,{"exact_cold_review":True,"receipt_sha256":rs,"source_files_unchanged":True});return r

def main():
    a=sys.argv[sys.argv.index("--")+1:]
    if len(a)==12 and a[0]=="stage":stage(a[1:11],a[11])
    elif len(a)==14 and a[0]=="cold":cold(a[1:11],a[11],a[12],a[13])
    else:raise ValueError("stage BASE SHA PLAN SHA NEUTRAL_STAGE RECEIPT_SHA CONTROL SHA CONTROL_PLAN SHA NEW_DIR; cold same inputs BAKED_DIR RECEIPT_SHA NEW_JSON")
if __name__=="__main__":main()
