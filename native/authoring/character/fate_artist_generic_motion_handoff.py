"""Original Fate generic motion handoff: actual Blender quaternion Action ->
unsigned native v1 absolute local rotation JSON. No rig/control baking,
GLB animation rewriting, geometry changes or runtime signing.
"""
import bpy,json,math,sys
from pathlib import Path
from mathutils import Matrix,Quaternion,Vector
try:
    from . import fate_artist_generic_rig_handoff as H
except ImportError:
    import fate_artist_generic_rig_handoff as H
need=H.expect
SCHEMA="fate.artist.generic-motion.v1"
EPS=H.EPS_REST
I=Matrix.Identity(4)

def norm(q):
    need(len(q)==4 and H.finite(q),"Finite xyzw quaternion required")
    n=math.sqrt(sum(float(x)*float(x)for x in q));need(n>1e-8 and abs(n-1)<=2e-5,"Unit authored quaternion required")
    return tuple(float(x)/n for x in q)
def qmul(a,b):
    x,y,z,w=a;X,Y,Z,W=b
    return (w*X+x*W+y*Z-z*Y,w*Y-x*Z+y*W+z*X,w*Z+x*Y-y*X+z*W,w*W-x*X-y*Y-z*Z)
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def nlerp(a,b,t):
    need(0<=t<=1 and dot(a,b)>0,"Explicit shortest-continuous interpolation required")
    return norm_unbounded(tuple((1-t)*x+t*y for x,y in zip(a,b)))
def norm_unbounded(q):
    n=math.sqrt(sum(x*x for x in q));need(n>1e-8 and math.isfinite(n),"Degenerate interpolation")
    return tuple(x/n for x in q)
def qxyzw(m):
    q=m.to_quaternion();return norm((q.x,q.y,q.z,q.w))
def qmat(q,translation):
    x,y,z,w=norm_unbounded(q);tx,ty,tz=translation
    # Independent scalar quaternion-to-matrix implementation, not Blender
    # evaluated pose. Row-major double arithmetic until comparison.
    return ((1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),tx),
            (2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),ty),
            (2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y),tz),
            (0.,0.,0.,1.))
def mul(a,b):return tuple(tuple(sum(float(a[r][k])*float(b[k][c])for k in range(4))for c in range(4))for r in range(4))
def err(a,b):return max(abs(float(a[r][c])-float(b[r][c]))for r in range(4)for c in range(4))
def check_matrix(a,b,label):
    e=err(a,b);need(math.isfinite(e)and e<=EPS,f"{label}: matrix delta {e}")
    return e
def finite_matrix(m):return H.finite(x for r in m for x in r)

def motion_plan(doc,baseplan):
    need(type(doc)is dict and set(doc)=={"schema","group_id","track_ids","action","fps","frames"}and doc["schema"]==SCHEMA,"Explicit generic authored motion plan")
    need(H.clean_id(doc["group_id"]),"Explicit semantic group ID")
    groups={g["id"]:g for g in baseplan["semantic_groups"]};g=groups.get(doc["group_id"])
    need(g is not None,"Explicit existing semantic group required")
    ids=doc["track_ids"];need(type(ids)is list and 0<len(ids)<=len(g["bones"])and all(H.clean_id(x)for x in ids)and len(set(ids))==len(ids)and set(ids)<=set(g["bones"]),"Explicit unique selected bone IDs inside semantic group")
    fps=doc["fps"];fr=doc["frames"]
    need(H.name(doc["action"])and type(fps)is int and 1<=fps<=240 and type(fr)is list and 2<=len(fr)<=240 and all(type(x)is int and 0<=x<=100000 for x in fr)and all(a<b for a,b in zip(fr,fr[1:])),"Bounded explicit integer frame clock/action")
    ts=[H.f32((x-fr[0])/fps)for x in fr]
    need(ts[0]==0 and 0<ts[-1]<=120 and all(a<b for a,b in zip(ts,ts[1:])),"Native float32 key clock invalid")
    by_id={x["id"]:x["bone"]for x in baseplan["bone_ids"]}
    return [by_id[x]for x in ids],ts

def glb_rest(raw,witness):
    glb=H.GLB(raw);nodes=glb.doc["nodes"];idx={n["name"]:i for i,n in enumerate(nodes)}
    parents={j:i for i,n in enumerate(nodes)for j in n.get("children",[])}
    bases={b["bone"]:H.local(nodes[idx[b["bone"]]])for b in witness["bones"].values()}
    for name,m in bases.items():need(H.rigid(m),"Neutral native local rest must be rigid: "+name)
    return nodes,idx,parents,bases

def load_neutral(blend,bs,baseplan_path,ps,stage_dir,rs):
    plan=H.inputs(blend,bs,baseplan_path,ps);_,_,w,tris=H.capture(plan)
    root=Path(stage_dir);rb=H.read(root/"receipt.json",1024*1024);H.exact(rb,rs);receipt=H.document(rb)
    raw=H.read(root/"character.glb",64*1024*1024);proof=H.verify_export(raw,w,tris)
    expected={"schema":H.SCHEMA,"source_blend_sha256":bs,"plan_sha256":ps,"source_unchanged":True,"proof":proof,"control_bake_performed":False}
    need(receipt==expected,"Exact neutral reviewed stage receipt mismatch")
    return plan,w,raw,proof

def action_rows(rig,doc,names):
    ad=rig.animation_data
    need(ad and ad.action and ad.action.name==doc["action"]and not ad.drivers and not ad.nla_tracks and ad.action_blend_type=="REPLACE" and ad.action_influence==1,"Exactly one explicit active authored Action, no NLA/drivers/blending")
    ac=ad.action;need(not ac.library and (not hasattr(ac,"slots")or len(ac.slots)<=1),"No linked or multi-slot Action in stage1")
    wanted={rig.pose.bones[n].path_from_id("rotation_quaternion"):n for n in names};curves={}
    for f in ac.fcurves:
        p=f.data_path;k=f.array_index
        need(p in wanted and type(k)is int and 0<=k<4 and (p,k)not in curves and not f.mute and not f.modifiers and f.extrapolation=="CONSTANT","Unexpected Euler/T/S/other bone/duplicate or modified FCurve")
        pts=list(f.keyframe_points)
        need(len(pts)==len(doc["frames"])and all(q.interpolation=="LINEAR"and H.finite(q.co)and float(q.co[0])==frame for q,frame in zip(pts,doc["frames"])),"Actual complete identical LINEAR quaternion key clock required")
        curves[p,k]=[float(q.co[1])for q in pts]
    need(len(curves)==4*len(names),"All four actual quaternion FCurves required for every selected bone")
    result={}
    for p,n in wanted.items():
        need(rig.pose.bones[n].rotation_mode=="QUATERNION","Explicit quaternion rotation mode required")
        seq=[]
        for j in range(len(doc["frames"])):
            # Blender quaternion FCurve storage w,x,y,z; output native xyzw.
            q=norm(tuple(curves[p,k][j]for k in (1,2,3,0)))
            need(not seq or dot(seq[-1],q)>1e-6,"Authored quaternion sign discontinuity/ambiguous 180 interpolation")
            seq.append(q)
        need(seq[0]==seq[-1],"Loop terminal key must exactly repeat first normalized authored rotation")
        result[n]=seq
    return result

def review_loaded(baseplan,w,raw,proof,doc):
    names,times=motion_plan(doc,baseplan);rig=bpy.data.objects.get(baseplan["rig_object"]);obj=bpy.data.objects.get(baseplan["mesh_object"])
    need(rig and obj and rig.type=="ARMATURE"and obj.type=="MESH"and rig.mode==obj.mode=="OBJECT","Actual named editable armature & skin source")
    need(not rig.constraints and not rig.data.animation_data and not obj.constraints and not obj.animation_data and not obj.data.animation_data and not (obj.data.shape_keys and obj.data.shape_keys.animation_data),"Unbaked object/data/morph animation or constraint")
    need(not any(p.constraints for p in rig.pose.bones),"Unbaked pose constraint")
    need(set(rig.pose.bones.keys())=={b["bone"]for b in w["bones"].values()},"Animated source bone name set differs")
    scene=bpy.context.scene;fr=doc["frames"];fps=doc["fps"]
    need(scene.render.fps==fps and scene.render.fps_base==1 and scene.frame_start==fr[0]and scene.frame_end==fr[-1]and scene.frame_current in fr and scene.frame_subframe==0,"Exact authored frame clock and saved key pose required")
    src=action_rows(rig,doc,names)
    # Detect unkeyed edits still observable in the loaded .blend. Do not
    # claim to inspect unsaved interactive UI state discarded by loading.
    now=scene.frame_current;before={b.name:b.matrix_basis.copy()for b in rig.pose.bones}
    scene.frame_set(now);bpy.context.view_layer.update()
    need(all(H.matrix_close(before[b.name],b.matrix_basis,1e-6)for b in rig.pose.bones),"Loaded unkeyed pose edits differ from evaluated Action")
    nodes,idx,parents,bases=glb_rest(raw,w)
    tracks={};motion=[]
    for n in names:
        rest=qxyzw(bases[n]);seq=[]
        for b in src[n]:
            q=tuple(H.f32(x)for x in norm_unbounded(qmul(rest,b)))
            need(not seq or dot(seq[-1],q)>0,"Absolute native key sign continuity failed")
            seq.append(q)
        tracks[n]=seq
        motion.append({"node":n,"rotation_xyzw":[[t,*q]for t,q in zip(times,seq)]})
    need(any(max(abs(x-y)for x,y in zip(q,src[n][0]))>EPS for n in names for q in src[n]),"No distinct authored motion")
    samples=[];local_max=world_max=0.;basis_max=0.
    slots=[]
    for j,frame in enumerate(fr):
        slots.append((float(frame),j,j,0.))
        if j+1<len(fr):slots.append(((frame+fr[j+1])*.5,j,j+1,.5))
    for frame,j,k,a in slots:
        scene.frame_set(int(frame),subframe=frame-int(frame));bpy.context.view_layer.update()
        # Actual native float32 time clock; evaluate the independent emitted
        # quaternion interpolation, even when the authored midpoint in
        # seconds differs slightly due to native float32 key serialization.
        sample_time=H.f32((frame-fr[0])/fps)
        ratio=0. if j==k else (sample_time-times[j])/(times[k]-times[j])
        need(0<=ratio<=1,"Actual sample outside native authored interval")
        locals={};actual_rows={}
        for b in rig.pose.bones:
            n=b.name;m=b.matrix;native_actual_world=H.C@m
            # Blender armature-local pose matrices. Root parent in native
            # is the identity armature node; child local uses real posed
            # parent inverse, not a guessed bone axis.
            actual_local=b.parent.matrix.inverted()@m if b.parent else native_actual_world
            need(H.rigid(actual_local)and H.rigid(native_actual_world)and H.rigid(b.matrix_basis),"Actual Blender pose is nonrigid/sheared: "+n)
            need(H.near(b.location,(0,0,0),1e-7)and H.near(b.scale,(1,1,1),1e-7),"Actual Blender pose T/S edit: "+n)
            rest=bases[n]
            if n in tracks:
                q=norm(tracks[n][j])if j==k else nlerp(tracks[n][j],tracks[n][k],ratio)
                basis_q=src[n][j]if j==k else nlerp(src[n][j],src[n][k],a)
                basis_error=check_matrix(b.matrix_basis,qmat(basis_q,(0,0,0)),f"Actual source quaternion FCurve pose {n}@{frame}")
                basis_max=max(basis_max,basis_error)
                expected=qmat(q,tuple(rest.translation))
            else:
                check_matrix(b.matrix_basis,I,f"Unselected bone pose changed {n}@{frame}")
                expected=H.rows(rest)
            local_max=max(local_max,check_matrix(actual_local,expected,f"Actual source vs native local {n}@{frame}"))
            locals[idx[n]]=expected;actual_rows[n]=H.rows(native_actual_world)
        # Independent scalar native FK of actual exported GLB graph, not a
        # reconstruction from the Blender pose. Preserve its real hierarchy.
        worlds={}
        for i in range(len(nodes)):
            path=[];seen=set();v=i
            while v not in worlds:
                need(v not in seen,"Native rig hierarchy cycle");seen.add(v);path.append(v)
                if v not in parents:break
                v=parents[v]
            for v in reversed(path):
                m=locals.get(v,H.rows(H.local(nodes[v])))
                worlds[v]=mul(worlds[parents[v]],m)if v in parents else m
        for n,q in actual_rows.items():
            world_max=max(world_max,check_matrix(q,worlds[idx[n]],f"Actual Blender vs native rig FK {n}@{frame}"))
        samples.append({"frame":frame,"seconds":sample_time,"actual_native_world_rows_sha256":H.digest(actual_rows),"native_expected_world_rows_sha256":H.digest([worlds[i]for i in range(len(nodes))])})
    # Neutralize ONLY this isolated loaded process to rederive the exact
    # neutral source witness. No source file save or user control baking.
    rig.animation_data_clear()
    for b in rig.pose.bones:b.matrix_basis=I
    scene.frame_set(fr[0]);bpy.context.view_layer.update()
    _,_,after,tris=H.capture(baseplan)
    need(H.digest(after)==H.digest(w)and H.verify_export(raw,after,tris)==proof,"Animated editable source differs from exact neutral deform asset")
    result={"version":1,"duration_seconds":times[-1],"tracks":motion}
    return result,{"schema":SCHEMA,"action":doc["action"],"semantic_group":doc["group_id"],"selected_track_ids":doc["track_ids"],"selected_track_names":names,"source_quaternion_key_rows_sha256":H.digest(src),"actual_pose_samples":samples,"actual_source_basis_max_matrix_delta":basis_max,"actual_native_local_max_matrix_delta":local_max,"actual_native_fk_max_matrix_delta":world_max,"original_neutral_witness_sha256":H.digest(w),"neutral_source_correspondence":True,"runtime_signed":False,"native_runtime_tested":False,"art_accepted":False}

def review(args):
    base,bs,bp,ps,stage,rs,anim,as_,mp,ms=args
    plan,w,raw,proof=load_neutral(base,bs,bp,ps,stage,rs)
    H.exact(H.read(anim,512*1024*1024),as_);mraw=H.read(mp,1024*1024);H.exact(mraw,ms);doc=H.document(mraw)
    motion_plan(doc,plan)
    bpy.ops.wm.open_mainfile(filepath=str(anim),use_scripts=False);bpy.context.view_layer.update()
    result,p=review_loaded(plan,w,raw,proof,doc)
    for path,lim,h in [(base,512*1024*1024,bs),(bp,1024*1024,ps),(Path(stage)/"receipt.json",1024*1024,rs),(Path(stage)/"character.glb",64*1024*1024,proof["glb_sha256"]),(anim,512*1024*1024,as_),(mp,1024*1024,ms)]:
        H.exact(H.read(path,lim),h)
    p.update({"neutral_blend_sha256":bs,"neutral_plan_sha256":ps,"neutral_stage_receipt_sha256":rs,"neutral_glb_sha256":proof["glb_sha256"],"action_blend_sha256":as_,"motion_plan_sha256":ms,"motion_json_sha256":H.digest(result),"source_files_unchanged":True})
    return result,p

def stage(args,out):
    need(bpy.app.background,"Use isolated background Blender review")
    p=Path(out);need(p.parent.is_dir()and not p.exists()and not p.is_symlink(),"Fresh motion output directory required")
    result,receipt=review(args);p.mkdir();H.write_new(p/"motion.json",result);H.write_new(p/"receipt.json",receipt);return receipt
def cold(args,stage_dir,receipt_sha,out):
    result,receipt=review(args);p=Path(stage_dir)
    rb=H.read(p/"receipt.json",1024*1024);H.exact(rb,receipt_sha)
    need(rb==H.canonical(receipt)and H.read(p/"motion.json",4*1024*1024)==H.canonical(result),"Independent cold review differs")
    H.write_new(out,{"exact_cold_review":True,"source_files_unchanged":True,"receipt_sha256":receipt_sha,"motion_json_sha256":receipt["motion_json_sha256"]});return receipt
def main():
    a=sys.argv[sys.argv.index("--")+1:]
    need(a and a[0]in ("stage","cold"),"Choose stage/cold with exact neutral/action/plan inputs")
    if a[0]=="stage":need(len(a)==12,"stage BASE SHA PLAN SHA NEUTRAL_STAGE RECEIPT_SHA ACTION SHA MOTION_PLAN SHA NEW_DIR");stage(a[1:11],a[11])
    else:need(len(a)==14,"cold BASE SHA PLAN SHA NEUTRAL_STAGE RECEIPT_SHA ACTION SHA MOTION_PLAN SHA STAGE_DIR RECEIPT_SHA NEW_JSON");cold(a[1:11],a[11],a[12],a[13])
if __name__=="__main__":main()
