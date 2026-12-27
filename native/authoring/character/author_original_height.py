"""Original taller adult body prototype. Coordinately adjust all mesh shape
keys and original authored skeletal rest bones; no external character or
motion data. This is deliberately a new rig-proportion family, not a
renderer scale trick; native eye/physical retarget checks must accept it.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index('--')+1:];src,out=args[:2];amount=float(args[2]) if len(args)==3 else .075;assert -.10<=amount<=.10;out=Path(out);out.mkdir(exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src)
def height(z):return z+amount*max(0,min(1,(z-.10)/(.91-.10)))
def sculpt(c):return (c.x,c.y,height(c.z))
rig=bpy.data.objects['Fate_HeadRig_v01'];old={}
for bone in rig.data.bones:old[bone.name]={'head':tuple(bone.head_local),'tail':tuple(bone.tail_local)}
changed=[]
for o in bpy.data.objects:
 if o.type!='MESH':continue
 m=o.data;before=[v.co.copy() for v in m.vertices]
 if m.shape_keys:
  for k in m.shape_keys.key_blocks:
   for v in k.data:v.co=sculpt(v.co)
  for i,v in enumerate(m.vertices):v.co=m.shape_keys.key_blocks[0].data[i].co
 else:
  for v in m.vertices:v.co=sculpt(v.co)
 m.update();delta=[(v.co-x).length for v,x in zip(m.vertices,before)]
 changed.append({'node':o.name,'max_m':max(delta)})
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig
bpy.ops.object.mode_set(mode='EDIT')
rest=[(b.name,b.head.copy(),b.tail.copy(),b.roll) for b in rig.data.edit_bones]
for name,h,t,roll in rest:
 b=rig.data.edit_bones[name];b.head=sculpt(h);b.tail=sculpt(t);b.roll=roll
bpy.ops.object.mode_set(mode='OBJECT');bpy.context.view_layer.update()
# Original connected hierarchy must remain exact in transformed rest space.
for b in rig.data.bones:
 h=Vector(sculpt(Vector(old[b.name]['head'])));t=Vector(sculpt(Vector(old[b.name]['tail'])))
 assert (b.head_local-h).length<1e-5 and (b.tail_local-t).length<1e-5,(b.name,b.head_local,b.tail_local)
restout={b.name:{'head':tuple(b.head_local),'tail':tuple(b.tail_local)} for b in rig.data.bones}
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
audit={'height_change_m':amount,'bones':len(restout),'old_bones':old,'new_bones':restout,'mesh_displacements':changed,'asset_sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()}
(out/'height-audit.json').write_text(json.dumps(audit,indent=2));print('Original tall prototype',audit['asset_sha256'],len(restout),'bones')
