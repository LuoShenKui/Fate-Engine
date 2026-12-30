"""Build only an editable and explicitly unaccepted original B05 side-shell study.
No signing, replacement of original source or final hair acceptance.
"""
import bpy,sys,json,math,bmesh,hashlib
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from pathlib import Path
from itertools import product,combinations
source,cage,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out=out.resolve()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,message):
 if not ok:raise ValueError(message)
receipt=json.loads((source/'support-fit-receipt.json').read_text());cage_doc=json.loads(cage.read_text())
need(receipt['candidate_glb_sha256']==sha(source/'candidate.glb')==cage_doc['source_glb_sha256'] and
     receipt['candidate_blend_sha256']==sha(source/'candidate.blend'),'Exact original support-repaired source required')
need(cage_doc['version']==1 and cage_doc['kind']=='artist_editable_rejected_side_shell_study','Explicit rejected-study cage schema required')
need(not out.exists() and out.parent.is_dir() and not out.is_relative_to(source.resolve()),'Choose isolated fresh study directory')
out.mkdir()
bpy.ops.wm.open_mainfile(filepath=str(source/'candidate.blend'),use_scripts=False)
rig=bpy.data.objects['Fate_HeadRig_v01'];cap=bpy.data.objects['Fate_Hair_Cap_Original'];mat=bpy.data.materials['Fate_Hair_Base']
head=bpy.data.objects['Fate_Head_Base_v01']
def geom(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[ev.matrix_world@x.co for x in m.vertices];t=[tuple(q.vertices) for q in m.loop_triangles];ev.to_mesh_clear();return v,t,BVHTree.FromPolygons(v,t,all_triangles=True)
cap_tree=geom(cap)[2]
# Explicit sculptable lateral cages in original Blender actor coordinates:
# each row z, front y, rear y, inner x at front/mid/rear. Chosen against
# actual original cross-section scan, not an automated portrait generator.
# Broad front and rear surfaces, layered with different outline tips.
cages={int(k):v for k,v in cage_doc['cages'].items()}
need(set(cages)=={0,1} and all(len(rows)==8 and all(len(row)==6 and all(math.isfinite(x) for x in row) and row[1]<row[2] for row in rows)
    and all(rows[i][0]>rows[i+1][0] for i in range(len(rows)-1)) for rows in cages.values()),'Invalid explicit source cage')
created=[];root_ids={}
for sign in (-1,1):
 for idx,rows in cages.items():
  name=f'Fate_SideLock_{sign}_{idx}';old=bpy.data.objects[name];bpy.data.objects.remove(old,do_unlink=True)
  # Two editable surfaces and stitched edges form a real continuous plate
  # shell, rather than a chain of tapered elliptical tube cross-sections.
  cols=9;nr=len(rows);v=[];uv=[];f=[]
  for layer in (0,1):
   for ri,(z,front,back,xf,xm,xb) in enumerate(rows):
    for ci in range(cols):
     u=ci/(cols-1);y=front+(back-front)*u
     x=(xf+(xm-xf)*2*u if u<=.5 else xm+(xb-xm)*(2*u-1))
     zz=z+(.006*math.sin(math.pi*u) if ri==nr-1 else 0)
     if ri==0:
      loc,n,t,d=cap_tree.ray_cast(Vector((sign*.25,y,zz)),Vector((-sign,0,0)),.5)
      if loc is None:raise ValueError('Author root outside actual hair cap')
      x=abs(loc.x)-.001
     thickness=.0035+.0025*math.sin(math.pi*ri/(nr-1))
     v.append((sign*(x+layer*thickness),y,zz));uv.append((u,ri/(nr-1)))
  stride=nr*cols
  for layer in (0,1):
   off=layer*stride
   for r in range(nr-1):
    for c in range(cols-1):
     a=off+r*cols+c;f.append((a,a+1,a+cols+1,a+cols))
  boundary=list(range(cols))+[r*cols+cols-1 for r in range(1,nr)]+[stride-1-i for i in range(1,cols)]+[r*cols for r in range(nr-2,0,-1)]
  for a,b in zip(boundary,boundary[1:]+boundary[:1]):f.append((a,b,b+stride,a+stride))
  mesh=bpy.data.meshes.new(name+'_ArtistSideShell');mesh.from_pydata(v,[],f);mesh.update();bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(mesh);bm.free();mesh.update()
  o=bpy.data.objects.new(name,mesh);bpy.context.scene.collection.objects.link(o);o.parent=rig;mesh.materials.append(mat)
  for p in mesh.polygons:p.use_smooth=True
  lay=mesh.uv_layers.new(name='Fate_UV0')
  for l in mesh.loops:lay.data[l.index].uv=uv[l.vertex_index]
  vg=o.vertex_groups.new(name='Fate_Head');vg.add(list(range(len(v))),1.,'REPLACE');mod=o.modifiers.new('Original head skin','ARMATURE');mod.object=rig
  roots=list(range(cols));vg=o.vertex_groups.new(name='ART_HairRoot_Inner');vg.add(roots,1,'REPLACE');root_ids[name]=roots
  o['FateArtTopology']='Artist editable two-surface side shell, original B05 role';o['FateArtRoot']='Inner root strip on actual original cap';created.append(o)
# Actual root and topology checks
skin=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Head_Base','Fate_Neck_Interface','Fate_Ear_','Fate_Eye_Surface','Fate_UpperLid','Fate_LowerLid','Fate_BaseBody','Fate_Original_Collar','Fate_Original_Tailored_Vest'))]
checks={}
for o in created:
 v,t,tree=geom(o);roots=[cap_tree.find_nearest(v[i])[3]*1000 for i in root_ids[o.name]]
 selfp={(a,b) for a,b in tree.overlap(tree) if a<b and not set(t[a])&set(t[b])}
 bm=bmesh.new();bm.from_mesh(o.data);manifold=all(e.is_manifold for e in bm.edges);bm.free()
 checks[o.name]={'vertices':len(v),'triangles':len(t),'root_max_mm':max(roots),'self_overlap':len(selfp),'manifold':manifold,'degenerate':sum((v[b]-v[a]).cross(v[c]-v[a]).length<1e-10 for a,b,c in t)}
body=[o for o in skin if o.data.shape_keys]
cases=[]
for vals in list(product((0,1),repeat=3))+[(.5,.5,.5)]:
 for k,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):head.data.shape_keys.key_blocks[k].value=w
 for name,rot in {'neutral':(0,0,0),'head_yaw':(0,0,20),'head_pitch':(15,0,0),'head_other':(-12,0,-18)}.items():
  for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(a) for a in (rot if b.name=='Fate_Head' else (0,0,0)))
  bpy.context.view_layer.update();skin_t=[(o.name,geom(o)[2]) for o in skin];hit={}
  for o in created:
   tree=geom(o)[2]
   for n,t in skin_t:
    if n==o.name:continue
    p=len(tree.overlap(t))
    if p:hit[o.name+' / '+n]=p
  cases.append({'head_shape':vals,'pose':name,'skin_overlap':hit})
for b in rig.pose.bones:b.rotation_euler=(0,0,0)
for k in head.data.shape_keys.key_blocks:k.value=0
bpy.context.view_layer.update()
pair_stats={}
for a,b in combinations(created,2):
 av,at,ag=geom(a);bv,bt,bg=geom(b);pairs=ag.overlap(bg)
 high=0;low=0
 for ia,ib in pairs:
  z=min([av[x].z for x in at[ia]]+[bv[x].z for x in bt[ib]])
  if z>1.61:high+=1
  else:low+=1
 pair_stats[a.name+' / '+b.name]={'root_zone_pairs':high,'below_root_pairs':low}
print('pair stats',pair_stats)
print('topology',checks,'skin overlap cases',sum(bool(c['skin_overlap'])for c in cases),'pairs',sum(sum(c['skin_overlap'].values())for c in cases))
print('first bad',[c for c in cases if c['skin_overlap']][:3])
(out/'audit.json').write_text(json.dumps({'kind':'hair_shell_study','signed_runtime':False,'visual_accepted':False,'full_hair_accepted':False,'source_glb_sha256':receipt['candidate_glb_sha256'],'cage_sha256':sha(cage),'checks':checks,'cases':cases,'cages':cages,'pair_stats':pair_stats},indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(out/'candidate.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'candidate.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
