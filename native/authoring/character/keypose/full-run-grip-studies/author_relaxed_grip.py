"""One independent relaxed runner grip art study; preserve exact original
full-run root/legs/torso/arm/wrist keys and Body-v03 geometry. Offline only.
"""
import bpy,sys,json,math,hashlib
from pathlib import Path
from collections import Counter
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];runrecipe,out=map(Path,args);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_full_run'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];body=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];oldaction=rig.animation_data.action
DIGITS={f'Fate_{d}{j}.{s}'for s in ('L','R')for d in ('Thumb','Index','Middle','Ring','Little')for j in (1,2)};assert DIGITS<=set(rig.pose.bones.keys())
# Existing fullrun hands: index/middle/ring/little flex shallow, thumb extends
# out and dorsal (actual hand-local L tip x=-.075,z=-.03, R +.059,z=-.045).
# New grip: independent variation in proximal/distal curl, modest convergent
# finger adduction; thumb arcs toward index rather than sticking out. A loose
# runner grip, not a clenched fist/punch. Preserve wrist and rest mesh; no new
# unsupported native channels beyond the unapproved source run study.
CURL={'Index':(45.,52.,3.),'Middle':(49.,57.,1.),'Ring':(52.,60.,-1.),'Little':(50.,56.,-3.)}
old=[]
for j in range(17):
 sc.frame_set(j+1);bpy.context.view_layer.update();old.append({'rot':{b.name:b.rotation_quaternion.copy()for b in rig.pose.bones},'loc':{b.name:b.location.copy()for b in rig.pose.bones},'scale':{b.name:b.scale.copy()for b in rig.pose.bones}})
rig.animation_data.action=None

def assign(q):
 for b in rig.pose.bones:
  b.rotation_mode='QUATERNION';b.rotation_quaternion=q['rot'][b.name];b.location=q['loc'][b.name];b.scale=q['scale'][b.name]
 bpy.context.view_layer.update()
def world_y(name,direction):
 b=rig.pose.bones[name];q=b.matrix.to_quaternion().normalized();want=((q@Vector((0,1,0))).rotation_difference(direction.normalized())@q).normalized();b.rotation_quaternion=(b.rotation_quaternion@q.inverted()@want).normalized();bpy.context.view_layer.update()
new=[]
for j,q in enumerate(old):
 assign(q)
 for side,sgn in [('L',1),('R',-1)]:
  h=rig.pose.bones['Fate_Hand.'+side];H=h.matrix.to_3x3()
  # Natural small convergence in palm plane as fingers curl, mirrored by
  # actual lateral thumb side; variation ≤3deg rather than forced overlap.
  for d,(p,a,adduct)in CURL.items():
   for idx,ang in [(1,p),(2,a)]:
    n=f'Fate_{d}{idx}.{side}';rot=(Quaternion((0,0,1),math.radians(-sgn*adduct if idx==1 else 0))@Quaternion((1,0,0),math.radians(ang))).normalized();rig.pose.bones[n].rotation_quaternion=rot
  bpy.context.view_layer.update()
  # Thumb proximal axis modestly outward/forward/inward, distal arcs toward
  # index. Explicitly avoid full thumb crossing or skin intersection; actual
  # source rest thumb is outward/dorsal, not a curl-only rotation.
  world_y(f'Fate_Thumb1.{side}',H@Vector((-sgn*.017,.020,.010)))
  world_y(f'Fate_Thumb2.{side}',H@Vector((sgn*.004,.020,.014)))
 new.append({'rot':{b.name:b.rotation_quaternion.copy()for b in rig.pose.bones},'loc':{b.name:b.location.copy()for b in rig.pose.bones},'scale':{b.name:b.scale.copy()for b in rig.pose.bones}})
assert all(tuple(a['rot'][n])==tuple(b['rot'][n])and tuple(a['loc'][n])==tuple(b['loc'][n])and tuple(a['scale'][n])==tuple(b['scale'][n])for a,b in zip(old,new)for n in a['rot']if n not in DIGITS)
assert all(tuple(a['loc'][n])==tuple(b['loc'][n])and tuple(a['scale'][n])==tuple(b['scale'][n])for a,b in zip(old,new)for n in DIGITS)
# Actual full geometry/skin check all 33 samples, no contact exemption.
mesh=body.data;mesh.calc_loop_triangles();tri=[tuple(x.vertices)for x in mesh.loop_triangles];verts=[v.co.copy()for v in mesh.vertices];groups={g.index:g.name for g in body.vertex_groups};weights=[{groups[x.group]:float(x.weight)for x in v.groups if groups[x.group]in rig.data.bones}for v in mesh.vertices];normal=[];areas=[];region=[]
for a,b,c in tri:
 u=(verts[b]-verts[a]).cross(verts[c]-verts[a]);areas.append(u.length*.5);normal.append(u.normalized());ag=Counter()
 for i in (a,b,c):ag.update(weights[i])
 region.append(ag.most_common(1)[0][0])
def at(rows,j):
 i=j//2;f=(j%2)*.5;a=rows[i];b=rows[min(16,i+1)];q={'rot':{},'loc':{},'scale':{}}
 for n in a['rot']:
  q['rot'][n]=a['rot'][n]if not f else a['rot'][n].slerp(b['rot'][n],f);q['loc'][n]=a['loc'][n]if not f else a['loc'][n].lerp(b['loc'][n],f);q['scale'][n]=a['scale'][n]if not f else a['scale'][n].lerp(b['scale'][n],f)
 assign(q)
def measure(rows,j):
 at(rows,j);dg=bpy.context.evaluated_depsgraph_get();e=body.evaluated_get(dg);em=e.to_mesh();pos=[v.co.copy()for v in em.vertices];e.to_mesh_clear();tree=BVHTree.FromPolygons(pos,tri,all_triangles=True,epsilon=0);pairs=sorted((a,b)for a,b in tree.overlap(tree)if a<b and not set(tri[a])&set(tri[b]));mat={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3()for b in rig.pose.bones};dot=[];rat=[];degen=0;bad=[]
 for i,(a,b,c)in enumerate(tri):
  v=(pos[b]-pos[a]).cross(pos[c]-pos[a]);A=v.length*.5;degen+=A<1e-10
  if areas[i]>1e-10:rat.append(A/areas[i])
  exp=Vector()
  for x in (a,b,c):
   for n,w in weights[x].items():exp+=(mat[n]@normal[i])*w
  if v.length>1e-9 and exp.length>1e-9:
   d=v.normalized().dot(exp.normalized());dot.append(d)
   if d<=0:bad.append({'triangle':i,'dominant':region[i],'dot':d})
 garment={}
 for o in sc.objects:
  if o.type=='MESH'and ('Pleated_Skirt'in o.name or 'Tailored_Vest'in o.name):
   eg=o.evaluated_get(dg);gm=eg.to_mesh();gm.calc_loop_triangles();gp=[body.matrix_world.inverted()@o.matrix_world@v.co for v in gm.vertices];gt=[tuple(q.vertices)for q in gm.loop_triangles];eg.to_mesh_clear();garment[o.name]=len(set(tree.overlap(BVHTree.FromPolygons(gp,gt,all_triangles=True,epsilon=0))))
 hands={}
 for side in ('L','R'):
  h=rig.pose.bones['Fate_Hand.'+side];H=h.matrix.inverted();tips={d:list(H@rig.pose.bones[f'Fate_{d}2.{side}'].tail)for d in ('Thumb','Index','Middle','Ring','Little')};hands[side]={'actual_hand_local_tips_m':tips,'thumb_abs_lateral_extent_m':abs(tips['Thumb'][0]),'longest_digit_forward_m':max(p[1]for n,p in tips.items()if n!='Thumb'),'thumb_dorsal_outward_z_m':tips['Thumb'][2]}
 return {'sample':j,'self_pairs':len(pairs),'self_regions':dict(Counter('/'.join(sorted((region[a],region[b])))for a,b in pairs)),'degenerate':int(degen),'min_area_ratio':min(rat),'low_area':sum(x<.1 for x in rat),'all_inverse':len(bad),'min_orientation':min(dot),'inverse_faces':bad,'body_garment_pairs':garment,'hand_metrics':hands}
reports={tag:[measure(rows,j)for j in range(33)]for tag,rows in [('old',old),('grip',new)]};passed=all(row['self_pairs']==0 and row['all_inverse']==0 and row['degenerate']==0 and row['low_area']==0 and max(row['body_garment_pairs'].values(),default=0)==0 for row in reports['grip'])
rec={'scope':'actual Body-v03 independent full-run same pose, only digit keys changed; strict full-body Blender skin, garment diagnostic; no native/visual acceptance','source_fullrun_private_sha256':source_sha,'source_fullrun_recipe_sha256':sha(runrecipe),'non_digit_local_rotation_location_scale_keys_exact_all17':True,'digit_location_scale_exact':True,'source_wrist_root_legs_timing_unchanged':True,'digit_bones':sorted(DIGITS),'curl_parameters_deg':CURL,'thumb_proximal_hand_local_direction_L':[-.017,.020,.010],'thumb_distal_hand_local_direction_L':[.004,.020,.014],'actual_reports':reports,'strict_skin_and_garment_pass':passed,'native_admitted':False,'visual_accepted':False}
(out/'grip-study-receipt.json').write_text(json.dumps(rec,indent=2)+'\n');recipe={'kind':'offline_digit-only_grip_art_study_on_unapproved_fullrun','source_recipe_sha256':sha(runrecipe),'digit_only_local_rotations_xyzw':{n:[[float(q['rot'][n].x),float(q['rot'][n].y),float(q['rot'][n].z),float(q['rot'][n].w)]for q in new]for n in sorted(DIGITS)},'other_tracks_unchanged':True,'native_admitted':False,'visual_accepted':False}
(out/'grip-source-recipe.json').write_text(json.dumps(recipe,indent=2)+'\n')
# Private editable independent action, original stored separately for A/B, no
# source file mutation even if strict gate rejects this one authored candidate.
rig.animation_data.action=None
for j,q in enumerate(new):
 sc.frame_set(j+1);assign(q)
 for b in rig.pose.bones:b.keyframe_insert(data_path='rotation_quaternion',frame=j+1)
 rig.pose.bones['Fate_Root'].keyframe_insert(data_path='location',frame=j+1)
for f in rig.animation_data.action.fcurves:
 for k in f.keyframe_points:k.interpolation='LINEAR'
rig.animation_data.action.name='UNAPPROVED full-run relaxed grip study';oldaction.use_fake_user=True;sc.frame_set(1);sc.name='UNAPPROVED offline fullrun grip study';sc['fate_offline_grip_study']=True;sc['source_fullrun_action_name']=oldaction.name
bpy.data.libraries.write(str(out/'private-editable-grip-study.blend'),{sc,oldaction},compress=True,fake_user=True)
assert sha(bpy.data.filepath)==source_sha
print('DONE grip strict pass?',passed,'recipe',sha(out/'grip-source-recipe.json'))
