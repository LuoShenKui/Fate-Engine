"""Author a rotation-only original rig pose cycle, with no external motion."""
import bpy,sys,math
from pathlib import Path
src,out=sys.argv[sys.argv.index('--')+1:];bpy.ops.wm.open_mainfile(filepath=src)
rig=bpy.data.objects['Fate_HeadRig_v01'];sc=bpy.context.scene
sc.render.fps=24;sc.frame_start=1;sc.frame_end=73
names={'Fate_ForeArm.L','Fate_ForeArm.R','Fate_Shin.L','Fate_Shin.R','Fate_Thumb1.L','Fate_Thumb1.R'}|{f'Fate_{d}{n}{s}' for d in ('Index','Middle','Ring','Little') for n in (1,2) for s in ('.L','.R')}
for b in rig.pose.bones:b.rotation_mode='XYZ'
for frame,pose in [(1,{}),(25,{'Fate_ForeArm.L':40,'Fate_ForeArm.R':-40,'Fate_Shin.L':35,'Fate_Shin.R':35}),(49,{**{f'Fate_{d}{n}{s}':30 for d in ('Index','Middle','Ring','Little') for n in (1,2) for s in ('.L','.R')},'Fate_Thumb1.L':20,'Fate_Thumb1.R':-20,'Fate_ForeArm.L':40,'Fate_ForeArm.R':-40,'Fate_Shin.L':35,'Fate_Shin.R':35}),(73,{})]:
 sc.frame_set(frame)
 for name in names:
  b=rig.pose.bones[name];b.rotation_euler=(math.radians(pose.get(name,0)),0,0);b.keyframe_insert(data_path='rotation_euler',frame=frame)
if rig.animation_data and rig.animation_data.action:
 action=rig.animation_data.action;action.name='FateOriginalArticulationProof'
 for fc in action.fcurves:
  for k in fc.keyframe_points:k.interpolation='LINEAR'
sc.frame_set(1);bpy.ops.export_scene.gltf(filepath=out,export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=True,export_force_sampling=True,export_frame_range=True,export_optimize_animation_size=False)
