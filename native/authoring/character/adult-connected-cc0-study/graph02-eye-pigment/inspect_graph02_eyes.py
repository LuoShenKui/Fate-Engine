"""Read-only actual graph02 eye UV/facing and real eyelid rim metadata."""
import bpy,sys,json,hashlib,math
from collections import defaultdict,Counter
from pathlib import Path
from mathutils import Vector
src,selection,out=map(Path,sys.argv[sys.argv.index('--')+1:]);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();assert sha(src)=='1188a58ac79323729c700487d869dc0e3a63f142750a77a230f198878906d0ba' and sha(selection)=='2c9122fad366c080b3aeda9b2ab5a79c7044f0a8a9df1f38ab44ff7e73406a63';before=sha(src);sel=json.loads(selection.read_bytes());bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False);s=bpy.context.scene;body=s.objects['Fate_Artist_CC0_Adult_ConnectedBody_Draft'];key='FATE_ARTIST_OrbitalAlmond_EnclosedSocket02';objs=[body]+[s.objects['Fate_Artist_CC0_Eye_'+side+'_Draft']for side in ('L','R')];coords={o.name:[tuple(o.matrix_world@v.co)for v in o.data.shape_keys.key_blocks[key].data]for o in objs}
def box(ps):return {'min':[min(x[i]for x in ps)for i in range(3)],'max':[max(x[i]for x in ps)for i in range(3)]}
def digest(o):m=o.data;return hashlib.sha256(json.dumps({'basis':[list(v.co)for v in m.shape_keys.key_blocks['Basis'].data],'faces':[list(p.vertices)for p in m.polygons]},sort_keys=True,separators=(',',':')).encode()).hexdigest()
result={'source_sha256':before,'selection_sha256':sha(selection),'source_unchanged':True,'source_key':key,'body_basis_topology_sha256':digest(body),'body_materials':[m.name if m else ''for m in body.data.materials],'body_uv_layers':[x.name for x in body.data.uv_layers],'eyes':{}}
for side,obj in zip(('L','R'),objs[1:]):
 m=obj.data;ps=coords[obj.name];b=box(ps);center=[(a+c)/2 for a,c in zip(b['min'],b['max'])];radii=[(c-a)/2 for a,c in zip(b['min'],b['max'])];rows=[((p[0]-center[0])/radii[0],(center[1]-p[1])/radii[1],(p[2]-center[2])/radii[2])for p in ps];front=[i for i,q in enumerate(rows)if q[1]>.90];uvs=[]
 for layer in m.uv_layers:
  alluv=[tuple(x.uv)for x in layer.data];fv=defaultdict(set)
  for l in m.loops:fv[l.vertex_index].add(alluv[l.index])
  frontuv=[x for i in front for x in fv[i]];uvs.append({'name':layer.name,'active_render':bool(layer.active_render),'range':[[min(v[k]for v in alluv),max(v[k]for v in alluv)]for k in (0,1)],'front_uv_range':[[min(v[k]for v in frontuv),max(v[k]for v in frontuv)]for k in (0,1)]if frontuv else None,'multi_uv_vertices':sum(len(v)>1 for v in fv.values()),'frontmost_uv':sorted(fv[max(range(len(rows)),key=lambda i:rows[i][1])])})
 # Existing ring topology and actual frontal centre/iris candidates measured,
 # no assumption source UV chart points forward.
 rad=[math.hypot(q[0],q[2])for q in rows];front_rings=Counter(round(x,4)for i,x in enumerate(rad)if rows[i][1]>0.5);rim=sel['sides'][side];bp=coords[body.name];upper=[bp[i]for i in rim['upper_arc']];lower=[bp[i]for i in rim['lower_arc']];rimpos=[bp[i]for i in rim['rim']]
 # Count exact external upper rim faces vs interior; no topology or face paint yet.
 edgefaces=defaultdict(list)
 for p in body.data.polygons:
  for a,b in zip(p.vertices,list(p.vertices)[1:]+list(p.vertices)[:1]):edgefaces[tuple(sorted((a,b)))].append(p.index)
 outer=set(rim['outer']);inner=set(rim['inner']);external=[];interior=[];ambig=[]
 for a,b in zip(rim['upper_arc'],rim['upper_arc'][1:]):
  ids=edgefaces[tuple(sorted((a,b)))];ef=[i for i in ids if set(body.data.polygons[i].vertices)&outer];inf=[i for i in ids if i not in ef and set(body.data.polygons[i].vertices)&inner];external+=ef;interior+=inf
  if len(ef)!=1:ambig.append([a,b,ids])
 result['eyes'][side]={'object':obj.name,'vertices':len(m.vertices),'faces':len(m.polygons),'topology_sha256':digest(obj),'material_names':[a.name if a else ''for a in m.materials],'eye_center_world':center,'eye_radii_world':radii,'front_norm_convention':'+x lateral,-y front,+z up','front_most_vertex':max(range(len(rows)),key=lambda i:rows[i][1]),'front_rings':sorted(front_rings.items()),'uv_layers':uvs,'rim_bbox':box(rimpos),'upper_rim_bbox':box(upper),'lower_rim_bbox':box(lower),'external_upper_rim_faces':sorted(set(external)),'inner_adjacent_upper_rim_faces':sorted(set(interior)),'ambiguous_upper_edges':ambig,'upper_arc_vertices':rim['upper_arc'],'rim_vertices':rim['rim']}
assert sha(src)==before;out.write_text(json.dumps(result,indent=2,sort_keys=True)+'\n')
