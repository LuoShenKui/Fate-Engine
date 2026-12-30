"""Actual private original source and user-authorized local guide alignment.
No geometry change, no reference copies in public deliverable."""
import bpy,sys,json,math,hashlib
from pathlib import Path
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view
source,template,studio_dir,crop_dir,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
sys.path.insert(0,str(studio_dir));import fate_technical_art_studio as st
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
before=sha(source);reg=json.loads((crop_dir/"private-registration.json").read_text())
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);st.register();s=bpy.context.scene;cfg=s.fate_art_studio
dg=bpy.context.evaluated_depsgraph_get()
# Explicit reference comparator landmarks on original actual geometry.
def world_points(o):
 ev=o.evaluated_get(dg);m=ev.to_mesh();p=[ev.matrix_world@v.co for v in m.vertices];ev.to_mesh_clear();return p
head=s.objects["Fate_Head_Base_v01"];cap=s.objects["Fate_Hair_Cap_Original"];pts=world_points(head);cp=world_points(cap)
crown=max(cp,key=lambda p:p.z)
zmin=min(p.z for p in pts)
menton=min((p for p in pts if p.z<zmin+.003 and abs(p.x)<.012),key=lambda p:p.y)
assert crown.z-menton.z>.15
cfg.center=(crown+menton)*.5;cfg.head_height=crown.z-menton.z;cfg.frame_scale=1.85
assert bpy.ops.fate_art.setup()=={"FINISHED"}
st.owned("FATE_LM_Crown").location=crown;st.owned("FATE_LM_Menton").location=menton;bpy.context.view_layer.update()
assert bpy.ops.fate_art.calibrate()=={"FINISHED"}
cfg.template_path=str(template);assert bpy.ops.fate_art.load_head_frame()=={"FINISHED"}
s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100
def pixel_world(guide,row,key):
    x,y=row[key];w,h=row["size"];scale=guide.empty_display_size
    return guide.matrix_world@Vector(((x/w-.5)*scale,(.5-y/h)*scale,0))
def errors(view,row,c,m):
 cam=st.owned(st.camera_name(view));g=st.owned(st.reference_name(view))
 def pos(p):return world_to_camera_view(s,cam,p)
 mc,mm=pos(c),pos(m);gc,gm=(pos(pixel_world(g,row,key))for key in("visible_outer_crown","menton"))
 # Approx manual guide target: exact vertical span and menton horizontal registration.
 return {"crown_vertical_m":(gc.y-mc.y)*cam.data.ortho_scale,"menton_vertical_m":(gm.y-mm.y)*cam.data.ortho_scale,"menton_horizontal_m":(gm.x-mm.x)*cam.data.ortho_scale,"crown_horizontal_residual_m":(gc.x-mc.x)*cam.data.ortho_scale}
results={}
for view,row in reg["views"].items():
 assert bpy.ops.fate_art.view(view=view)=={"FINISHED"};bpy.context.view_layer.update()
 cam=st.owned(st.camera_name(view));inv=cam.matrix_world.inverted();mp=inv@menton
 size=float(row["size"][0]);pixels=row["menton"][1]-row["visible_outer_crown"][1];scale=(crown.z-menton.z)*size/pixels
 mx,my=row["menton"];dx=mp.x-(mx/size-.5)*scale;dy=mp.y-(.5-my/size)*scale
 cfg.reference_path=str(crop_dir/(view+".png"));cfg.reference_scale=scale/cam.data.ortho_scale;cfg.reference_offset=(dx,dy);cfg.reference_opacity=.45
 assert bpy.ops.fate_art.reference()=={"FINISHED"};bpy.context.view_layer.update()
 guide=st.owned(st.reference_name(view));assert guide.hide_render and not guide.data.packed_file
 r=errors(view,row,crown,menton);assert max(abs(r[k])for k in ("crown_vertical_m","menton_vertical_m","menton_horizontal_m"))<2e-6,r
 results[view]={"before":r,"camera_matrix":st.mat_rows(cam.matrix_world),"guide_matrix":st.mat_rows(guide.matrix_world),"guide_size":guide.empty_display_size}
# Deliberately modify only explicit studio marker, no source geometry; re-calibrate.
moved=menton+Vector((0,0,-.012));st.owned("FATE_LM_Menton").location=moved;bpy.context.view_layer.update()
assert bpy.ops.fate_art.calibrate()=={"FINISHED"};bpy.context.view_layer.update()
for view,row in reg["views"].items():
 cam=st.owned(st.camera_name(view));g=st.owned(st.reference_name(view))
 assert st.mat_rows(g.matrix_world)==results[view]["guide_matrix"] and g.empty_display_size==results[view]["guide_size"]
 r=errors(view,row,crown,moved);assert abs(r["menton_vertical_m"]-.012)<2e-6,r
 results[view]["after_recalibration"]=r
# Restore chosen original markers and cameras; unchanged source file.
st.owned("FATE_LM_Menton").location=menton;bpy.context.view_layer.update();assert bpy.ops.fate_art.calibrate()=={"FINISHED"};bpy.context.view_layer.update()
for view,row in reg["views"].items():
 r=errors(view,row,crown,menton);assert max(abs(r[k])for k in ("crown_vertical_m","menton_vertical_m","menton_horizontal_m"))<2e-6
 results[view]["restored"]=r
# Explicit intended comparison inventory; capture geometry+transforms for same actual original poses.
head_names=[o.name for o in s.objects if o.type=="MESH"and (o.name=="Fate_Head_Base_v01"or o.name.startswith(("Fate_Eye_Surface_","Fate_UpperLid_","Fate_LowerLid_","Fate_Brow_","Fate_MouthLine","Fate_NoseInterior","Fate_Ear","Fate_Neck_Interface")))]
hair_names=[o.name for o in s.objects if o.type=="MESH"and(o.name=="Fate_Hair_Cap_Original"or o.name.startswith(("Fate_Fringe_","Fate_BackLock_","Fate_SideLock_")))]
assert len(head_names)>10 and len(hair_names)>10
def mesh_witness(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh()
 d={"vertices":[list(ev.matrix_world@v.co)for v in m.vertices],"faces":[list(p.vertices)for p in m.polygons]};ev.to_mesh_clear()
 return digest(d)
witness={n:mesh_witness(s.objects[n])for n in sorted(set(head_names+hair_names))}
for o in s.objects:
 if o.type=="MESH":o.hide_render=o.name not in set(head_names+hair_names)
cfg.reference_path="";cfg.template_path="";cfg.destination=""
assert sha(source)==before
bpy.ops.wm.save_as_mainfile(filepath=str(out/"private-original-calibration.blend"),compress=True)
receipt={"source_sha256":before,"template_sha256":sha(template),"private_reference_sha256":reg["source_sha256"],"results":results,"head_names":sorted(head_names),"hair_names":sorted(hair_names),"evaluated_original_geometry_witness":witness,"source_unchanged":True,"private_blend_sha256":sha(out/"private-original-calibration.blend"),"art_accepted":False,"runtime_accepted":False}
(out/"private-calibration-receipt.json").write_text(json.dumps(receipt,indent=2))
print("ACTUAL STUDIO CALIBRATION DRIFT",[(v,r["before"],r["after_recalibration"])for v,r in results.items()])
