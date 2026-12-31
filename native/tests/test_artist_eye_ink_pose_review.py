"""Actual Blender isolated controlled shape pose, no art or blink certification."""
import bpy,sys,json,hashlib,math,copy
from pathlib import Path
from mathutils import Vector
module_dir,canonical_dir,action,out=Path(sys.argv[sys.argv.index("--")+1]),Path(sys.argv[sys.argv.index("--")+2]),sys.argv[sys.argv.index("--")+3],Path(sys.argv[sys.argv.index("--")+4])
sys.path.insert(0,str(module_dir));sys.path.insert(0,str(canonical_dir))
import fate_artist_eye_ink_attachment as I
import fate_artist_eye_ink_pose_review as P
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def require(ok,msg):assert ok,msg
def actual_object(name,verts,faces):
 m=bpy.data.meshes.new(name);m.from_pydata(verts,[],faces);m.update();o=bpy.data.objects.new(name,m);bpy.context.scene.collection.objects.link(o);return o
def active(o):
 for q in bpy.context.selected_objects:q.select_set(False)
 o.select_set(True);bpy.context.view_layer.objects.active=o
def clear_select(o):
 for v in o.data.vertices:v.select=False
 for e in o.data.edges:e.select=False
 for p in o.data.polygons:p.select=False
def sel_edges(o,es):
 active(o);clear_select(o)
 for e in o.data.edges:e.select=I.edge(*e.vertices)in es
def sel_faces(o,faces):
 active(o);clear_select(o)
 for p in o.data.polygons:p.select=p.index in faces
def sel_vertex(o,i):
 active(o);clear_select(o);o.data.vertices[i].select=True
def assert_ok(op,**k):
 r=op(**k);require(r=={"FINISHED"},str(r))
def fail(fn,label,neg):
 try:fn()
 except (ValueError,RuntimeError,KeyError,TypeError,OSError,IndexError)as e:neg.append({"case":label,"reason":str(e)});return
 raise AssertionError("Negative unexpectedly accepted: "+label)
def skin_fixture(name,collision=False):
 n=8;V=[]
 for radius,z in ((.020,0),(.035,0),(.015,-.005),(.035,-.012)):
  V.extend((radius*math.cos(2*math.pi*j/n),radius*math.sin(2*math.pi*j/n),z)for j in range(n))
 V+=[(0,0,-.007),(0,0,-.012)]
 F=[]
 for j in range(n):
  k=(j+1)%n;F.extend([(j,n+j,n+k),(j,n+k,k)])
 for j in range(n):
  k=(j+1)%n;F.extend([(j,k,2*n+k),(j,2*n+k,2*n+j),(2*n+j,2*n+k,4*n)])
 for j in range(n):
  k=(j+1)%n;F.extend([(n+j,3*n+j,3*n+k),(n+j,3*n+k,n+k),(3*n+k,3*n+j,4*n+1)])
 # Negative-only actual posterior face crossing: same exterior band,
 # closed geometry with deliberate posterior hub physically through strip.
 o=actual_object(name,V,F)
 uv=o.data.uv_layers.new(name="SkinUV");uv.active_render=True
 for p in o.data.polygons:
  for li in p.loop_indices:
   q=o.data.vertices[o.data.loops[li].vertex_index].co;uv.data[li].uv=(q.x/.08+.5,q.y/.08+.5)
 o.shape_key_add(name="Basis");k=o.shape_key_add(name="SyntheticBlinkMetadata",from_mix=False);k.value=0
 return o
def strip_fixture(skin,name):
 # Explicit actual selected exterior band triangle 3 and directed
 # margin edge 1->2; artist-authored quad on two cross-sections.
 fi=3;tr,vs,n=I.triangle(skin,fi);p0,p1,p2=vs
 # The exact triangle ordered ids need storage; choose actual source
 # barycentric by requested vertex identity, not by hidden order.
 coords={i:v for i,v in zip(tr["ordered_vertices"],vs)};A=coords[1];B=coords[2];C=coords[10];T=(B-A).normalized();M=(C-A)-T*(C-A).dot(T)-n*(C-A).dot(n);M=-M.normalized()
 cursors=[];verts=[]
 for t in (.24,.76):
  q=A*(1-t)+B*t
  qskin=A*(1-t)*.92+B*t*.92+C*.08
  h=.00025;d=.00035
  cursors.extend([list(q),list(qskin)]);verts.extend([q+n*h+M*d,qskin+n*h])
 f=[0,1,3,2];normal=(verts[1]-verts[0]).cross(verts[3]-verts[0])
 if normal.dot(n)<0:f=list(reversed(f))
 o=actual_object(name,[list(q)for q in verts],[f[:3],[f[0],f[2],f[3]]]);o["fate_art_material_role"]="EyeInk";o["fate_art_export_node"]="Fate_EyeInkSynthetic"
 mat=bpy.data.materials.new(name+"_SyntheticUnreviewedInk");o.data.materials.append(mat)
 uv=o.data.uv_layers.new(name="EyeInkUV0");uv.active_render=True
 U=[(0,0),(0,1),(1,0),(1,1)]
 # Match actual authored face winding and positive UV orientation.
 if I.ep.signed_area([U[i]for i in f])<0:U=[(u,1-v)for u,v in U]
 for p in o.data.polygons:
  for i in p.loop_indices:uv.data[i].uv=U[o.data.loops[i].vertex_index]
 return o,cursors

def fixture(name,kind):
    skin=skin_fixture(name+"Skin")
    strip,c=strip_fixture(skin,name+"Ink")
    k=skin.data.shape_keys.key_blocks["SyntheticBlinkMetadata"]
    # Artist-like explicit partial upper aperture compression; no claim that
    # this closed socket is a human Blink or has actual paired eye proxies.
    for i in list(range(8))+list(range(16,24)):
        q=k.data[i].co
        if q.y>0:q.y*=.55
    if kind=="collision":
        # Explicit known synthetic support triangle and authored cross-section.
        # Raise the actual posterior hub through this posed strip's center.
        A,B,C=[k.data[i].co.copy() for i in (1,2,10)]
        row,_,_=I.triangle(skin,3)
        a,b,c0=[k.data[i].co.copy() for i in row["ordered_vertices"]]
        N=(b-a).cross(c0-a).normalized();T=(B-A).normalized()
        M=(C-A)-T*(C-A).dot(T)-N*(C-A).dot(N);M=-M.normalized()
        q=(A+B)*.5
        margin=q+N*.00025+M*.00035
        inner=q*.92+C*.08+N*.00025
        k.data[32].co=(margin+inner)*.5+N*.00045
    if kind=="collapse":
        k.data[2].co=k.data[1].co
    bpy.context.view_layer.update()
    band=I.band(skin,"L","CLOSED_RIM_DRAFT",list(range(8)),list(range(8,16)),[1,2,3],list(range(16)))
    rows=[I.attach(skin,strip,band,i,"MARGIN" if i%2==0 else "SKIN",3,c[i],[1,2] if i%2==0 else None) for i in range(4)]
    record=I.make_record(skin,strip,band,rows)
    return skin,strip,record

def create():
    out.mkdir(exist_ok=False);bpy.ops.wm.read_factory_settings(use_empty=True)
    s,t,r=fixture("Positive","controlled")
    before=(I.snapshot(s),I.snapshot(t,True))
    key="SyntheticBlinkMetadata"
    review=P.require_review(s,t,r,key,bpy.context.scene)
    require(len(review["actual_samples"])==9 and review["source_only_closed_rim_pose"] and review["existing_open_blink_proxy_review"] is None,"Incorrect pose scope")
    rows=review["actual_samples"]
    require(rows[0]["rebuilt_posed_strip"]["actual_world_rows_sha256"]!=rows[-1]["rebuilt_posed_strip"]["actual_world_rows_sha256"],"No actual strip motion")
    require((I.snapshot(s),I.snapshot(t,True))==before,"Source changed")
    neg=[]
    q=copy.deepcopy(r);q["attachments"][0]["margin_edge_t"]+=.01
    fail(lambda:P.poses(s,t,q,key,bpy.context.scene),"tampered actual anchor",neg)
    fail(lambda:P.poses(s,t,r,"Basis",bpy.context.scene),"invalid Basis target",neg)
    fail(lambda:P.poses(s,t,r,key,bpy.context.scene,[s,t]),"closed draft cannot be verified blink",neg)
    p=s.data.shape_keys.key_blocks[key].data[1];old=p.co.copy();p.co.x+=.0001
    fail(lambda:P.poses(s,t,r,key,bpy.context.scene),"stale key rows",neg);p.co=old
    uv=t.data.uv_layers.active.data[0];old=uv.uv.copy();uv.uv.x=.3
    fail(lambda:P.poses(s,t,r,key,bpy.context.scene),"stale UV",neg);uv.uv=old
    k=s.data.shape_keys.key_blocks[key];k.value=.25
    fail(lambda:P.poses(s,t,r,key,bpy.context.scene),"nonneutral posed source",neg);k.value=0
    require(P.require_review(s,t,r,key,bpy.context.scene)==review,"Restored source proof differs")
    bad={}
    for typ in ("collision","collapse"):
        sk,st,rr=fixture(typ,typ)
        bad[typ]=P.poses(sk,st,rr,key,bpy.context.scene)
        require(not bad[typ]["sampled_pose_geometry_pass"],"Actual physical negative passed "+typ)
        fail(lambda:P.require_review(sk,st,rr,key,bpy.context.scene),"strict physical "+typ,neg)
        bpy.data.objects.remove(sk,do_unlink=True);bpy.data.objects.remove(st,do_unlink=True)
    require(any(x["rebuilt_posed_strip"] and x["rebuilt_posed_strip"]["full_posed_skin_contact_pairs"]>0 for x in bad["collision"]["actual_samples"]),"Actual pose-only contact negative not reproduced")
    require(any(x["degenerate_or_invalid_anchor_vertices"] for x in bad["collapse"]["actual_samples"]),"Actual collapse anchor negative not reproduced")
    require((I.snapshot(s),I.snapshot(t,True))==before,"Source changed")
    w=I.write_new(out/"attachment.json",r)
    src=out/"Fate-EyeInk-Pose-Synthetic.blend";bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(src))
    result={"actual_source_sha256":sha(src),"attachment_sha256":w,"positive":review,"physical_negatives":bad,"negatives":neg,"source_unchanged":True}
    (out/"receipt.json").write_text(json.dumps(result,indent=2))
    print("ACTUAL EYE INK POSE REVIEW",len(rows),len(neg))

def cold():
    rec=json.loads((out/"receipt.json").read_text());src=out/"Fate-EyeInk-Pose-Synthetic.blend"
    require(sha(src)==rec["actual_source_sha256"],"Stale saved source")
    bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False)
    r=I.path_read(out/"attachment.json",rec["attachment_sha256"])
    proof=P.require_review(bpy.data.objects["PositiveSkin"],bpy.data.objects["PositiveInk"],r,"SyntheticBlinkMetadata",bpy.context.scene)
    require(proof==rec["positive"] and sha(src)==rec["actual_source_sha256"],"Cold replay not exact")
    (out/"cold-receipt.json").write_text(json.dumps({"exact_cold_replay":True,"source_sha256":sha(src),"attachment_sha256":rec["attachment_sha256"]},indent=2))
    print("ACTUAL COLD POSE REVIEW PASS")
if action=="create":create()
elif action=="cold":cold()
else:raise ValueError(action)
