import bpy,sys,json,math
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from collections import defaultdict, Counter
from pathlib import Path
src,out=sys.argv[sys.argv.index('--')+1:]
bpy.ops.wm.open_mainfile(filepath=src)
o=bpy.data.objects['Fate_BaseBody_v01']; rig=bpy.data.objects['Fate_HeadRig_v01']
m=o.data;m.calc_loop_triangles();tris=[tuple(t.vertices) for t in m.loop_triangles]
vs=[v.co.copy() for v in m.vertices]
adj=defaultdict(set); edges=Counter();links=defaultdict(list)
for p in m.polygons:
 q=list(p.vertices)
 for i,a in enumerate(q):
  b=q[(i+1)%len(q)];adj[a].add(b);adj[b].add(a);edges[tuple(sorted((a,b)))]+=1
  links[a].append((q[i-1],b))
remaining=set(range(len(vs))); components=[]
while remaining:
 stack=[remaining.pop()];c=0
 while stack:
  v=stack.pop();c+=1;n=adj[v]&remaining;remaining-=n;stack.extend(n)
 components.append(c)
bad_vertex=[]
for v,ls in links.items():
 g=defaultdict(set)
 for a,b in ls:g[a].add(b);g[b].add(a)
 if any(len(x)!=2 for x in g.values()):bad_vertex.append(v);continue
 todo=set(g);st=[todo.pop()]
 while st:
  a=st.pop();n=g[a]&todo;todo-=n;st.extend(n)
 if todo:bad_vertex.append(v)
groups={g.index:g.name for g in o.vertex_groups}
weight_bad=[]
for v in m.vertices:
 ws=[g.weight for g in v.groups if groups[g.group] in rig.data.bones]
 if abs(sum(ws)-1)>1e-5 or len(ws)>4:weight_bad.append(v.index)
def area(vs,t):a,b,c=(vs[i] for i in t);return (b-a).cross(c-a).length/2
rest=[area(vs,t) for t in tris]
def overlap(x):
 tree=BVHTree.FromPolygons(x,tris,all_triangles=True,epsilon=0)
 pairs=set()
 for a,b in tree.overlap(tree):
  if a>=b or set(tris[a])&set(tris[b]):continue
  pairs.add((a,b))
 return pairs
def region(t):
 x=sum(vs[i].x for i in t)/3;z=sum(vs[i].z for i in t)/3
 return 'hands' if abs(x)>.41 and z<.94 else 'arms' if abs(x)>.17 and z>.95 else 'body'
def report(x,base=None):
 ar=[area(x,t) for t in tris];ratio=[a/b for a,b in zip(ar,rest) if b>1e-10];pair=overlap(x)
 rr=Counter('/'.join(sorted([region(tris[a]),region(tris[b])])) for a,b in pair)
 new=pair-(base or set())
 return {'triangle_count':len(tris),'degenerate_area_lt_1e-10':sum(a<1e-10 for a in ar),'min_area_ratio':min(ratio),'area_ratio_below_0.1':sum(r<.1 for r in ratio),'max_area_ratio':max(ratio),'nonadjacent_BVH_candidates':len(pair),'candidate_regions':dict(rr),'sample_new_pairs':[{'a':a,'b':b,'a_rest':tuple(sum((vs[i] for i in tris[a]),Vector())/3),'b_rest':tuple(sum((vs[i] for i in tris[b]),Vector())/3)} for a,b in sorted(new)[:20]],'new_candidates':len(new),'new_candidate_regions':dict(Counter('/'.join(sorted([region(tris[a]),region(tris[b])])) for a,b in new))},pair
res={'vertices':len(vs),'components':components,'nonmanifold_edges':sum(n!=2 for n in edges.values()),'nonmanifold_vertex_links':len(bad_vertex),'non_normalized_or_overweight_vertices':len(weight_bad)}
res['rest'],base=report(vs)
def pose(name,rotations):
 for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=(0,0,0)
 for bone,rot in rotations.items():rig.pose.bones[bone].rotation_euler=tuple(math.radians(x) for x in rot)
 bpy.context.view_layer.update()
 deps=bpy.context.evaluated_depsgraph_get();ev=o.evaluated_get(deps);mesh=ev.to_mesh();positions=[v.co.copy() for v in mesh.vertices];ev.to_mesh_clear()
 res[name],_=report(positions,base)
pose('elbow_bend_45',{'Fate_ForeArm.L':(45,0,0),'Fate_ForeArm.R':(-45,0,0)})
pose('knee_bend_35',{'Fate_Shin.L':(35,0,0),'Fate_Shin.R':(35,0,0)})
pose('fingers_curl_30',{f'Fate_{d}{n}{s}':(30,0,0) for d in ('Index','Middle','Ring','Little') for n in (1,2) for s in ('.L','.R')})
pose('thumb_20',{'Fate_Thumb1.L':(20,0,0),'Fate_Thumb1.R':(-20,0,0)})
for sign in (-1,1):
 for degrees in (10,20,30):
  pose(f'thumb_sweep_{sign}_{degrees}',{'Fate_Thumb1.L':(sign*degrees,0,0),'Fate_Thumb1.R':(-sign*degrees,0,0)})
for degrees in (15,30,45):
 pose(f'finger_sweep_{degrees}',{f'Fate_{d}{n}{s}':(degrees,0,0) for d in ('Index','Middle','Ring','Little') for n in (1,2) for s in ('.L','.R')})
pose('combined_pose',{'Fate_ForeArm.L':(40,0,0),'Fate_ForeArm.R':(-40,0,0),'Fate_Shin.L':(35,0,0),'Fate_Shin.R':(35,0,0),**{f'Fate_{d}{n}{s}':(30,0,0) for d in ('Index','Middle','Ring','Little') for n in (1,2) for s in ('.L','.R')},'Fate_Thumb1.L':(20,0,0),'Fate_Thumb1.R':(-20,0,0)})
for b in rig.pose.bones:b.rotation_euler=(0,0,0)
for label,weights in [('waist',{'FATE_BODY_DRAFT_Waist':1}),('shoulder',{'FATE_BODY_DRAFT_Shoulder':1}),('leg',{'FATE_BODY_DRAFT_LegBuild':1}),('combined',{'FATE_BODY_DRAFT_Waist':1,'FATE_BODY_DRAFT_Shoulder':1,'FATE_BODY_DRAFT_LegBuild':1})]:
 for k in o.data.shape_keys.key_blocks:
  if k.name.startswith('FATE_BODY_DRAFT_'):k.value=weights.get(k.name,0)
 bpy.context.view_layer.update();ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());me=ev.to_mesh();positions=[v.co.copy() for v in me.vertices];ev.to_mesh_clear();res['morph_'+label],_=report(positions,base)
Path(out).write_text(json.dumps(res,indent=2));print(json.dumps(res,indent=2))
