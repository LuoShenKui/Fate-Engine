"""Actual Blender neutral authoring fixture, not character art.
Creates selected exterior triangle band, real user-style capture operations,
positive supported and directed margin anchors, independent preview/cold review,
real stale/tamper/physical contact negatives.
"""
import bpy,sys,json,hashlib,math,copy
from pathlib import Path
from mathutils import Vector
module_dir,canonical_dir,action,out=Path(sys.argv[sys.argv.index("--")+1]),Path(sys.argv[sys.argv.index("--")+2]),sys.argv[sys.argv.index("--")+3],Path(sys.argv[sys.argv.index("--")+4])
sys.path.insert(0,str(module_dir));sys.path.insert(0,str(canonical_dir))
import fate_artist_eye_ink_attachment as I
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
 o=actual_object(name,[list(q)for q in verts],[f]);o["fate_art_material_role"]="EyeInk";o["fate_art_export_node"]="Fate_EyeInkSynthetic"
 mat=bpy.data.materials.new(name+"_SyntheticUnreviewedInk");o.data.materials.append(mat)
 uv=o.data.uv_layers.new(name="EyeInkUV0");uv.active_render=True
 U=[(0,0),(0,1),(1,0),(1,1)]
 # Match actual authored face winding and positive UV orientation.
 if I.ep.signed_area([U[i]for i in f])<0:U=[(u,1-v)for u,v in U]
 for p in o.data.polygons:
  for i in p.loop_indices:uv.data[i].uv=U[o.data.loops[i].vertex_index]
 return o,cursors
def make_ui(skin,strip,cursors):
 s=bpy.context.scene.fate_eye_ink_attach;s.skin=skin;s.strip=strip;s.side="L";s.mode="CLOSED_RIM_DRAFT";s.arc_start=1
 sel_edges(skin,I.cycles_edges(list(range(8))));assert_ok(bpy.ops.fate_eyeink.capture_cycle,kind="rim")
 sel_edges(skin,I.cycles_edges(list(range(8,16))));assert_ok(bpy.ops.fate_eyeink.capture_cycle,kind="outer")
 sel_edges(skin,{I.edge(1,2),I.edge(2,3)});assert_ok(bpy.ops.fate_eyeink.capture_cycle,kind="arc")
 sel_faces(skin,list(range(16)));assert_ok(bpy.ops.fate_eyeink.capture_band)
 for i,c in enumerate(cursors):
  sel_vertex(strip,i);assert_ok(bpy.ops.fate_eyeink.choose_vertex)
  if i%2==0:s.anchor_kind="MARGIN";sel_edges(skin,{I.edge(1,2)})
  else:s.anchor_kind="SKIN";sel_faces(skin,[3])
  bpy.context.scene.cursor.location=c;assert_ok(bpy.ops.fate_eyeink.capture_anchor)
 return s,I.draft(s)
def create():
 out.mkdir(exist_ok=False);bpy.ops.wm.read_factory_settings(use_empty=True);I.register()
 skin=skin_fixture("ArtistSyntheticSkin");strip,cursors=strip_fixture(skin,"ArtistSyntheticEyeInk");bpy.context.view_layer.update()
 before=(I.snapshot(skin),I.snapshot(strip,True));s,r=make_ui(skin,strip,cursors)
 V,proof=I.require_review(skin,strip,r);require(proof["neutral_geometry_pass"]and proof["skin_bvh_pairs"]==0 and all(proof[q]["geometry_pass"] and proof[q]["skin_bvh_pairs"]==0 for q in ("actual_authored_strip","actual_reconstructed_preview")),"Positive dual actual contact failed")
 require(len(r["attachments"])==4 and sum(x["kind"]=="MARGIN"for x in r["attachments"])==2,"Explicit support/margin ownership")
 assert_ok(bpy.ops.fate_eyeink.preview);pr=[o for o in bpy.context.scene.objects if o.get("fate_eye_ink_preview")];require(len(pr)==1 and pr[0]["fate_art_staged"]==False,"Nonexportable preview")
 require((I.snapshot(skin),I.snapshot(strip,True))==before,"Actual source changed")
 s.path=str(out/"attachment.json");assert_ok(bpy.ops.fate_eyeink.export);wsha=s.expected_sha;assert_ok(bpy.ops.fate_eyeink.review)
 neg=[];b=r["band"];row=r["attachments"][1]
 fail(lambda:I.band(skin,"L","OPEN_RETOPO_DRAFT",b["rim"],b["outer_support"],b["directed_upper_arc"],b["selected_triangle_faces"]),"closed rim cannot pass open retopo eligibility",neg)
 fail(lambda:I.band(skin,"L","CLOSED_RIM_DRAFT",b["rim"],b["outer_support"],b["directed_upper_arc"],b["selected_triangle_faces"][:-1]),"missing actual exterior face",neg)
 fail(lambda:I.attach(skin,strip,b,1,"SKIN",18,cursors[1]),"posterior/unselected triangle",neg)
 fail(lambda:I.attach(skin,strip,b,1,"SKIN",3,list(skin.data.vertices[1].co)),"barycentric edge vertex",neg)
 fail(lambda:I.attach(skin,strip,b,1,"SKIN",3,[5,5,5]),"cursor outside selected support",neg)
 fail(lambda:I.attach(skin,strip,b,0,"MARGIN",3,cursors[0],[2,1]),"reversed directed margin",neg)
 fail(lambda:I.attach(skin,strip,b,0,"MARGIN",3,cursors[0],[0,1]),"unmarked margin edge",neg)
 q=copy.deepcopy(r);q["attachments"][1]["triangle"]["ordered_loop_corners"].reverse();fail(lambda:I.evaluate(skin,strip,q),"tampered corner ordering",neg)
 q=copy.deepcopy(r);q["attachments"][1]["barycentric"][0]+=.01;fail(lambda:I.evaluate(skin,strip,q),"tampered barycentric value",neg)
 q=copy.deepcopy(r);q["attachments"][0]["margin_overhang_m"]+=.0001;fail(lambda:I.evaluate(skin,strip,q),"tampered overhang value",neg)
 q=copy.deepcopy(r);q["attachments"].pop();fail(lambda:I.evaluate(skin,strip,q),"unbound actual strip vertex",neg)
 q=copy.deepcopy(r);q["attachments"][1]=q["attachments"][0];fail(lambda:I.evaluate(skin,strip,q),"duplicate actual strip vertex",neg)
 other=strip.copy();other.data=strip.data.copy();other.name="DifferentActualArtistStrip";bpy.context.scene.collection.objects.link(other)
 fail(lambda:I.make_record(skin,other,b,r["attachments"]),"no silent rebind onto distinct identical strip",neg);bpy.data.objects.remove(other,do_unlink=True)
 q=copy.deepcopy(r);q["attachments"][0]["skin_band_sha256"]="0"*64;fail(lambda:I.evaluate(skin,strip,q),"tampered explicit band association",neg)
 # Actual stale changes independently, restore exact bytes after each.
 p=skin.data.uv_layers.active.data[0];u=p.uv.copy();p.uv.x+=.01;fail(lambda:I.evaluate(skin,strip,r),"stale actual skin UV",neg);p.uv=u
 p=strip.data.uv_layers.active.data[0];u=p.uv.copy();p.uv.x=.1 if u.x==0 else .9;fail(lambda:I.evaluate(skin,strip,r),"stale actual strip UV",neg);p.uv=u
 v=skin.data.vertices[0];a=v.co.copy();v.co.z+=.0001;fail(lambda:I.evaluate(skin,strip,r),"stale actual skin neutral",neg);v.co=a
 v=strip.data.vertices[0];a=v.co.copy();v.co.z+=.0001;fail(lambda:I.evaluate(skin,strip,r),"stale artist strip position",neg);v.co=a
 old=skin.matrix_world.copy();skin.location.x+=.001;bpy.context.view_layer.update();fail(lambda:I.evaluate(skin,strip,r),"stale actual skin matrix",neg);skin.matrix_world=old;bpy.context.view_layer.update()
 k=skin.data.shape_keys.key_blocks["SyntheticBlinkMetadata"];p=k.data[0];a=p.co.copy();p.co.z+=.0001;fail(lambda:I.evaluate(skin,strip,r),"stale actual source key rows",neg);p.co=a
 k.value=.25;fail(lambda:I.evaluate(skin,strip,r),"nonneutral actual shape key metadata",neg);k.value=0
 slid=k.slider_max;k.slider_max=1.4;fail(lambda:I.evaluate(skin,strip,r),"stale actual shape-key slider metadata",neg);k.slider_max=slid
 sub=skin.modifiers.new("Unsupported actual subdivision","SUBSURF");fail(lambda:I.evaluate(skin,strip,r),"unsupported modifier before attachment",neg);skin.modifiers.remove(sub)
 require(I.require_review(skin,strip,r)[1]==proof,"Restored exact neutral source proof")
 # Actual contact negative from separate source whose closed posterior hub
 # protrudes into artist strip. It is valid explicit source band geometry,
 # not a mocked BVH result or an exception.
 coll=skin_fixture("SyntheticSkinDeliberatePosteriorCross");cl,cur=strip_fixture(coll,"SyntheticInkDeliberatePosteriorCross")
 center=sum((cl.matrix_world@v.co for v in cl.data.vertices),Vector())/len(cl.data.vertices);center.z=.00040
 coll.data.vertices[32].co=center;coll.data.shape_keys.key_blocks[0].data[32].co=center;coll.data.shape_keys.key_blocks[1].data[32].co=center;bpy.context.view_layer.update()
 cb=I.band(coll,"L","CLOSED_RIM_DRAFT",list(range(8)),list(range(8,16)),[1,2,3],list(range(16)));rr=[I.attach(coll,cl,cb,i,"MARGIN"if i%2==0 else"SKIN",3,cur[i],[1,2]if i%2==0 else None)for i in range(4)];cr=I.make_record(coll,cl,cb,rr);_,cp=I.evaluate(coll,cl,cr)
 require(cp["skin_bvh_pairs"]>0 and not cp["neutral_geometry_pass"],"Actual deliberate posterior skin contact not detected")
 fail(lambda:I.require_review(coll,cl,cr),"real line/skin intersection with valid anchor rows",neg)
 bpy.data.objects.remove(coll,do_unlink=True);bpy.data.objects.remove(cl,do_unlink=True)
 # Real regression of the exact QA gap. Shift authored strip tangentially
 # by 20um inside the existing 25um capture tolerance, keeping anchors
 # and their reconstructed neutral strip fixed. A deliberately raised
 # actual posterior hub touches only the narrow raw-source leading sliver.
 micron=skin_fixture("SyntheticSkinMicroContactOnlyRaw");mi,mc=strip_fixture(micron,"SyntheticInkMicroContactOnlyRaw")
 A=micron.data.vertices[1].co.copy();B=micron.data.vertices[2].co.copy();T=(B-A).normalized()
 recon_pts=[v.co.copy()for v in mi.data.vertices]
 for v in mi.data.vertices:v.co+=T*.000020
 mi.data.update()
 p=(recon_pts[2]+recon_pts[3])*.5+T*.000010;p.z=.0002503
 micron.data.vertices[32].co=p
 micron.data.shape_keys.key_blocks[0].data[32].co=p;micron.data.shape_keys.key_blocks[1].data[32].co=p
 bpy.context.view_layer.update()
 mb=I.band(micron,"L","CLOSED_RIM_DRAFT",list(range(8)),list(range(8,16)),[1,2,3],list(range(16)))
 mr=[I.attach(micron,mi,mb,i,"MARGIN"if i%2==0 else"SKIN",3,mc[i],[1,2]if i%2==0 else None)for i in range(4)]
 mm=I.make_record(micron,mi,mb,mr);_,mp=I.evaluate(micron,mi,mm)
 require(0<mp["max_authored_to_actual_preview_distance_m"]<=I.RECON and mp["actual_authored_strip"]["skin_bvh_pairs"]>0 and mp["actual_reconstructed_preview"]["skin_bvh_pairs"]==0 and mp["actual_reconstructed_preview"]["geometry_pass"] and not mp["neutral_geometry_pass"],"Raw-only contact within capture tolerance regression not reproduced: "+json.dumps(mp))
 fail(lambda:I.require_review(micron,mi,mm),"actual raw-only skin contact within reconstruction tolerance",neg)
 bpy.data.objects.remove(micron,do_unlink=True);bpy.data.objects.remove(mi,do_unlink=True)
 fail(lambda:I.write_new(out/"attachment.json",r),"exclusive existing witness path",neg)
 fail(lambda:I.path_read(out/"attachment.json","0"*64),"wrong exact saved witness SHA",neg)
 fail(lambda:I.parse(b'{"x":1,"x":2}'),"duplicate witness keys",neg)
 fail(lambda:I.parse(b'{"x":NaN}'),"nonfinite witness JSON",neg)
 fail(lambda:I.parse(b'{"x":'+b'9'*400+b'}'),"oversized numeric witness token",neg)
 fail(lambda:I.encode({"x":"a"*(I.MAX_BYTES+1)}),"bounded serialized witness",neg)
 # Re-establish exact positive selected UI pointer after negative.
 require((I.snapshot(skin),I.snapshot(strip,True))==before and sha(out/"attachment.json")==wsha,"Actual source and saved witness immutable")
 bpy.context.preferences.filepaths.save_version=0;src=out/"Fate-EyeInk-Attachment-Synthetic.blend";bpy.ops.wm.save_as_mainfile(filepath=str(src))
 d={"kind":"actual-neutral-eye-ink-attachment-synthetic-fixture","source_sha256":sha(src),"saved_witness_sha256":wsha,"positive_neutral_proof":proof,"negative_contact_actual_proof":cp,"negative_raw_only_within_tolerance_contact_actual_proof":mp,"actual_negative_count":len(neg),"actual_negatives":neg,"actual_UI_capture_vertices":4,"actual_UI_preview_count":1,"source_unchanged":True,"material_alpha_pose_art_native_acceptance":False}
 (out/"actual-receipt.json").write_text(json.dumps(d,indent=2));print(json.dumps(d,indent=2))
def cold():
 src=out/"Fate-EyeInk-Attachment-Synthetic.blend";r=json.loads((out/"actual-receipt.json").read_text());h=sha(src);require(h==r["source_sha256"],"Exact saved source changed")
 I.register();bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False)
 s=bpy.context.scene.fate_eye_ink_attach;require(s.skin.name=="ArtistSyntheticSkin"and s.strip.name=="ArtistSyntheticEyeInk","Cold explicit source owners changed")
 d=I.path_read(out/"attachment.json",r["saved_witness_sha256"]);V,p=I.require_review(s.skin,s.strip,d);require(p==r["positive_neutral_proof"],"Cold actual review changed");assert_ok(bpy.ops.fate_eyeink.review)
 require(sha(src)==h and sha(out/"attachment.json")==r["saved_witness_sha256"],"Cold review source/witness mutated")
 res={"source_sha256":h,"saved_witness_sha256":r["saved_witness_sha256"],"actual_cold_review_exact":True,"actual_positive_proof":p,"source_unchanged":True}
 (out/"cold-receipt.json").write_text(json.dumps(res,indent=2));print(json.dumps(res,indent=2))
if action=="create":create()
elif action=="cold":cold()
else:raise ValueError(action)
