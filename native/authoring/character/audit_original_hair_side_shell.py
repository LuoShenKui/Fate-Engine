"""Native Blender contact review of actual independent side-shell topology. No auto acceptance."""
import bpy,sys,json,math,bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from itertools import product,combinations
from pathlib import Path
src,out=sys.argv[sys.argv.index('--')+1:];bpy.ops.wm.open_mainfile(filepath=src)
rig=bpy.data.objects['Fate_HeadRig_v01'];cap=bpy.data.objects['Fate_Hair_Cap_Original'];head=bpy.data.objects['Fate_Head_Base_v01']
new=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('Fate_SideLock_')]
old=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Hair_Cap_Original','Fate_Fringe_','Fate_BackLock_'))]
skin=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Head_Base','Fate_Neck_Interface','Fate_Ear_','Fate_Eye_Surface','Fate_UpperLid','Fate_LowerLid','Fate_BaseBody','Fate_Original_Collar','Fate_Original_Tailored_Vest'))]
body=[o for o in skin if o.data.shape_keys and any(k.name.endswith(('Waist','Shoulder','LegBuild')) for k in o.data.shape_keys.key_blocks)]
def geo(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[ev.matrix_world@x.co for x in m.vertices];t=[tuple(q.vertices) for q in m.loop_triangles];ev.to_mesh_clear()
 return v,t,BVHTree.FromPolygons(v,t,all_triangles=True)
def neutral_audit():
 g={o.name:geo(o)for o in new+old}
 out={}
 for o in new:
  av,at,ag=g[o.name]
  for q in old:
   bv,bt,bg=g[q.name];pairs=ag.overlap(bg);hi=lo=0
   for ia,ib in pairs:
    # mark overlaps occurring below the visible root neighborhood
    z=min([av[i].z for i in at[ia]]+[bv[i].z for i in bt[ib]])
    if z>=1.57:hi+=1
    else:lo+=1
   if hi+lo:out[o.name+' / '+q.name]={'cap_root_pairs':hi,'lower_layer_pairs':lo}
 return out
layer=neutral_audit()
cases=[]
poses={'neutral':{},'head_yaw':{'Fate_Head':(0,0,20)},'head_pitch':{'Fate_Head':(15,0,0)},'head_other':{'Fate_Head':(-12,0,-18)},
'neck_tilt':{'Fate_Neck':(8,0,10),'Fate_Head':(0,0,-10)},'chest_lean':{'Fate_Chest':(15,0,0)}}
for vals in list(product((0,1),repeat=3))+[(.5,.5,.5)]:
 for k,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):head.data.shape_keys.key_blocks[k].value=w
 for weight in (0,1):
  for o in body:
   for k in o.data.shape_keys.key_blocks:
    if k.name.endswith(('Waist','Shoulder','LegBuild')):k.value=weight
  for name,rot in poses.items():
   for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(a) for a in rot.get(b.name,(0,0,0)))
   bpy.context.view_layer.update();skin_t=[(o.name,geo(o)[2])for o in skin];g={o.name:geo(o)for o in new};cap_tree=geo(cap)[2];hit={};roots={}
   for o in new:
    v,t,tree=g[o.name];group=o.vertex_groups['ART_HairRoot_Inner']
    ids=[x.index for x in o.data.vertices if any(y.group==group.index for y in x.groups)]
    roots[o.name]=max(cap_tree.find_nearest(v[i])[3]*1000 for i in ids)
    for n,t in skin_t:
     p=len(tree.overlap(t))
     if p:hit[o.name+' / '+n]=p
   pair={}
   for x,y in combinations(g,2):
    p=len(g[x][2].overlap(g[y][2]))
    if p:pair[x+' / '+y]=p
   cases.append({'head_shape':vals,'body_weight':weight,'pose':name,'skin_overlap':hit,'panel_overlap':pair,'root_gap_max_mm':roots})
for o in [head,*body]:
 for k in o.data.shape_keys.key_blocks:k.value=0
for b in rig.pose.bones:b.rotation_euler=(0,0,0)
bpy.context.view_layer.update()
topology={}
for o in new:
 v,t,tree=geo(o);bm=bmesh.new();bm.from_mesh(o.data);manifold=all(e.is_manifold for e in bm.edges);bm.free()
 topology[o.name]={'vertices':len(v),'triangles':len(t),'manifold':manifold,
  'degenerate':sum((v[b]-v[a]).cross(v[c]-v[a]).length<1e-10 for a,b,c in t),
  'self_overlap':len({(a,b) for a,b in tree.overlap(tree) if a<b and not set(t[a])&set(t[b])})}
skin_ok=len(cases)==108 and all(not c['skin_overlap'] and not c['panel_overlap'] and max(c['root_gap_max_mm'].values())<=2.5 for c in cases)
topology_ok=all(r['manifold'] and not r['degenerate'] and not r['self_overlap'] for r in topology.values())
lower_pairs=sum(v['lower_layer_pairs'] for v in layer.values())
Path(out).write_text(json.dumps({'version':1,'kind':'artist_hair_shell_contact_review','topology':topology,
 'skin_root_panel_gate':skin_ok and topology_ok,'old_hair_lower_layer_pairs':lower_pairs,
 'full_hair_contact_gate':skin_ok and topology_ok and lower_pairs==0,
 'visual_accepted':False,'neutral_old_hair_layer_overlap':layer,'cases':cases},indent=2)+'\n')
print('cases',len(cases),'skin',sum(sum(c['skin_overlap'].values())for c in cases),'panel',sum(sum(c['panel_overlap'].values())for c in cases),'max root',max(max(c['root_gap_max_mm'].values())for c in cases))
print('neutral old hair layer upper/lower',sum(v['cap_root_pairs']for v in layer.values()),sum(v['lower_layer_pairs']for v in layer.values()),layer)
