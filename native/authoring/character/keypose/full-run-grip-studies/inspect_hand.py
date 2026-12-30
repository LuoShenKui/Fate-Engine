import bpy,json,sys
from pathlib import Path
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_full_run'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];sc.frame_set(1);bpy.context.view_layer.update();r={}
for side in ('L','R'):
 h=rig.pose.bones['Fate_Hand.'+side];hm=h.matrix.inverted();resth=h.bone.matrix_local.inverted();a={}
 for digit in ('Thumb','Index','Middle','Ring','Little'):
  for j in (1,2):
   n=f'Fate_{digit}{j}.{side}';b=rig.pose.bones[n];a[n]={'head_hand':list(hm@b.head),'tail_hand':list(hm@b.tail),'rest_head_hand':list(resth@b.bone.head_local),'rest_tail_hand':list(resth@b.bone.tail_local),'actual_local_rotation_wxyz':list(b.rotation_quaternion),'axis_hand':[[float((hm@b.matrix)[i][j])for i in range(3)]for j in range(3)]}
 r[side]=a
Path(sys.argv[sys.argv.index('--')+1]).write_text(json.dumps(r,indent=2)+'\n')
for side,a in r.items():
 print(side)
 for n,x in a.items():print(n,'rest',tuple(round(v,3)for v in x['rest_head_hand']),'->',tuple(round(v,3)for v in x['rest_tail_hand']),'actual',tuple(round(v,3)for v in x['head_hand']),'->',tuple(round(v,3)for v in x['tail_hand']))
