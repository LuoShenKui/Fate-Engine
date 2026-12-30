"""One isolated wider elbow transition proposal, original identity/rig/rest
geometry untouched. Existing offline pose study only. No native admission.
"""
import bpy,sys,json,math,hashlib,importlib
from pathlib import Path
from collections import Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];baseline,out=map(Path,args);out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath)
m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_motion_study'));bpy.context.window.scene=sc
rig=sc.objects[sc['fate_keypose_rig']];body=next(o for o in sc.objects if o.name.startswith('Fate_BaseBody_v01_KeyposeDraft'));me=body.data;me.calc_loop_triangles();tris=[tuple(t.vertices) for t in me.loop_triangles];verts=[v.co.copy()for v in me.vertices]
rest_sig=m.rest_signature(rig);rest_vertices=[tuple(v.co)for v in me.vertices];rest_tris=tris;uv=[[tuple(x.uv)for x in l.data]for l in me.uv_layers];shapes={k.name:[tuple(v.co)for v in k.data]for k in me.shape_keys.key_blocks}if me.shape_keys else {};assert len(verts)==2484 and len(tris)==4964
orig_action=rig.animation_data.action;rig.animation_data.action=None
d,t,c=m.baseline(baseline.read_bytes());r={b.name:(b.parent.matrix_local.inverted()@b.matrix_local).to_quaternion().normalized() if b.parent else m.QID for b in rig.data.bones}
# Preserve source actual offline key quaternions through action playback;
# no reference source asset rewritten.
def pose(tag,i):
 if tag=='offline':
  rig.animation_data.action=orig_action;sc.frame_set(i+1)
 else:
  rig.animation_data.action=None
  for b in rig.pose.bones:
   b.rotation_mode='QUATERNION';b.rotation_quaternion=m.QID if tag=='neutral' else m.original_basis(b.name,i,t,r);b.location=(0,0,0);b.scale=(1,1,1)
 bpy.context.view_layer.update()
groups={g.index:g.name for g in body.vertex_groups};defnames=set(rig.data.bones.keys())
def weight_rows():return [{groups[g.group]:float(g.weight)for g in v.groups if groups[g.group]in defnames}for v in me.vertices]
oldw=weight_rows()
def area(p,tri):a,b,c0=(p[i]for i in tri);return (b-a).cross(c0-a).length*.5
restarea=[area(verts,q)for q in tris];restnorm=[((verts[b]-verts[a]).cross(verts[c0]-verts[a])).normalized()for a,b,c0 in tris]
def measure(tag,i):
 pose(tag,i);w=weight_rows();dgraph=bpy.context.evaluated_depsgraph_get();o=body.evaluated_get(dgraph);ev=o.to_mesh();p=[v.co.copy()for v in ev.vertices];o.to_mesh_clear();assert len(p)==len(verts)
 tree=BVHTree.FromPolygons(p,tris,all_triangles=True,epsilon=0);pairs={(a,b)for a,b in tree.overlap(tree)if a<b and not set(tris[a])&set(tris[b])};areas=[area(p,q)for q in tris];rat=[a/b for a,b in zip(areas,restarea)if b>1e-10];dot=[];armdots=[];matrices={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3() for b in rig.pose.bones}
 for j,q in enumerate(tris):
  a,b,c0=q;cur=(p[b]-p[a]).cross(p[c0]-p[a]);exp=Vector();ag=Counter()
  for v in q:
   for n,ww in w[v].items():exp+=(matrices[n]@restnorm[j])*ww;ag[n]+=ww
  if cur.length<1e-9 or exp.length<1e-9:continue
  dd=cur.normalized().dot(exp.normalized());dot.append(dd)
  name=ag.most_common(1)[0][0]
  if any(x in name for x in ('Arm','Hand','Thumb','Index','Middle','Ring','Little')):armdots.append(dd)
 return {'pose':tag,'native_row':i,'zero_area':sum(a<1e-10 for a in areas),'min_area_ratio':min(rat),'below_point1_area_ratio':sum(x<.1 for x in rat),'self_pairs':len(pairs),'min_arm_hand_orientation':min(armdots),'arm_hand_nonpositive':sum(x<=0 for x in armdots),'max_neutral_position_delta_m':max((a-b).length for a,b in zip(p,verts)) if tag=='neutral'else None},p
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=540;sc.render.resolution_y=540;sc.render.resolution_percentage=100;sc.display.shading.light='STUDIO';sc.display.shading.color_type='SINGLE';sc.display.shading.single_color=(.62,.60,.58);sc.display.shading.show_cavity=True
review=out/'review';review.mkdir();images={}
def render(tag,label,i):
 pose(tag,i)
 for view in ('front','profile'):
  sc.camera=next(o for o in sc.objects if o.type=='CAMERA' and o.name.startswith('Fate_Keypose_'+view));p=review/f'{label}-{tag}-{i:02d}-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
report={}
for label in ('before','after'):
 if label=='after':
  changes=[];W=.095
  for s in ('L','R'):
   ua='Fate_UpperArm.'+s;fa='Fate_ForeArm.'+s;el=rig.data.bones[fa].head_local;axis=(rig.data.bones[fa].tail_local-rig.data.bones[ua].head_local).normalized()
   for i,v in enumerate(verts):
    w=oldw[i]
    if not set(w)<={ua,fa} or not w:continue
    dist=(v-el).dot(axis)
    if abs(dist)>=W:continue
    a=(dist+W)/(2*W);a=a*a*(3-2*a);target={ua:1-a,fa:a}
    if max(abs(w.get(n,0)-target[n])for n in target)<1e-6:continue
    for n in w:body.vertex_groups[n].remove([i])
    for n,ww in target.items():
     if ww>1e-9:body.vertex_groups[n].add([i],ww,'REPLACE')
    changes.append({'vertex':i,'side':s,'relative_longitudinal_m':float(dist),'new_forearm_weight':float(a)})
  neww=weight_rows();changed={x['vertex']for x in changes};assert changed and all(neww[i]==oldw[i]for i in range(len(verts))if i not in changed);assert all(abs(sum(w.values())-1)<1e-5 and len(w)<=4 for w in neww)
  assert rest_vertices==[tuple(v.co)for v in me.vertices]and rest_tris==[tuple(t.vertices)for t in me.loop_triangles]and uv==[[tuple(x.uv)for x in l.data]for l in me.uv_layers]and shapes==({k.name:[tuple(v.co)for v in k.data]for k in me.shape_keys.key_blocks}if me.shape_keys else {})and rest_sig==m.rest_signature(rig)
  (out/'weight-rule-delta.json').write_text(json.dumps({'scope':'offline proposal not native asset; widened elbow blend only','halfwidth_m':W,'formula':'smoothstep((signed longitudinal distance from elbow + .095)/.19), two original arm influences only','modified_vertices':changes,'original_topology_positions_uv_shapes_and_rig_rest_exact':True,'all_other_deform_weights_exact':True,'max_four_influences':True,'unit_weight_sum':True,'native_admitted':False},indent=2)+'\n')
 rows={};row,p=measure('neutral',0);rows['neutral']=row
 for tag in ('baseline','offline'):rows[tag]=[measure(tag,i)[0]for i in range(17)]
 report[label]=rows
 render('neutral',label,0);render('offline',label,0);render('offline',label,4)
 assert sha(bpy.data.filepath)==source_sha
report['review_hashes']=images;report['original_offline_blend_sha256']=source_sha;report['source_topology_unchanged']=True;report['rig_rest_unchanged']=True;report['native_admitted']=False;report['visual_accepted']=False
(out/'weight-transition-receipt.json').write_text(json.dumps(report,indent=2)+'\n');sc.name='UNAPPROVED wider elbow skin study';sc['fate_offline_weight_repair']=True;rig.animation_data.action=orig_action;sc.frame_set(1);bpy.data.libraries.write(str(out/'offline-weight-proposal.blend'),{sc},compress=True,fake_user=True)
print('DONE actual isolated wider elbow skin proposal; NOT native or art accepted')
