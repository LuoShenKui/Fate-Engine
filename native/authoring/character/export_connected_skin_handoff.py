"""Unsigned artist-connected skin -> explicit semantic split Blender library + GLB.
Run in a fresh isolated background Blender process. No source saves, inferred
weights, old vertex indices, native Cook, role/signing or artistic acceptance.
"""
import bpy,sys,json,math,hashlib,tempfile,shutil
from pathlib import Path
from mathutils import Matrix
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from capture_connected_skin_source import main as capture_main
from verify_connected_skin_split import verify,verify_source,document,read,exact,expect,sha,ROLE_NAMES
from preflight_original_dcc_glb import GLB
PIN_LIMIT=512*1024*1024
JSON_LIMIT=128*1024*1024
SCENE_NAME='FATE_Connected_Skin_Split_Unsigned'
def digest(x):return sha(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode())
def path(p,existing):
 p=Path(p).absolute()
 expect(not p.is_symlink() and p.parent.resolve(strict=True)==p.parent,'Canonical trusted local non-symlink paths required')
 if existing:expect(p.is_file() and p.resolve(strict=True)==p,'Expected ordinary explicit input file')
 else:expect(not p.exists(),'Output must be fresh')
 return p
def autoexec_off():
 expect(bpy.app.background and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,'Actual background/no-autoexec/no-autopack required')
def isolated(entry=None):
 autoexec_off()
 expect(not bpy.data.filepath and sys.argv.count('--')==1,'Refuse active loaded state; explicit single CLI delimiter')
 flags=sys.argv[1:sys.argv.index('--')];fixed=['--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python']
 expect(len(flags)==len(fixed)+1 and flags[:-1]==fixed,'Only exact documented fresh background single-script invocation allowed')
 own=Path(entry if entry else __file__).resolve(strict=True);expect(own in (HERE/'export_connected_skin_handoff.py',HERE/'test_export_connected_skin_handoff.py') and Path(flags[-1]).resolve(strict=True)==own,'Exact tool entry required')
 scene=bpy.context.scene;objs={o.name:o for o in bpy.data.objects}
 expect(len(bpy.data.scenes)==1 and scene.name=='Scene' and {k:o.type for k,o in objs.items()}=={'Cube':'MESH','Camera':'CAMERA','Light':'LIGHT'} and {o.name for o in scene.objects}==set(objs),'Pristine factory scene inventory required')
 cube=objs['Cube'];expect(len(cube.data.vertices)==8 and len(cube.data.edges)==12 and len(cube.data.polygons)==6 and tuple(cube.location)==(0.,0.,0.) and tuple(cube.rotation_euler)==(0.,0.,0.) and tuple(cube.scale)==(1.,1.,1.) and scene.camera==objs['Camera'] and len(scene.collection.children)==1 and scene.collection.children[0].name=='Collection' and len(scene.collection.objects)==0 and {o.name for o in scene.collection.children[0].objects}==set(objs) and not scene.collection.children[0].children and not bpy.data.libraries and not bpy.data.texts and not bpy.data.actions and all(o.parent is None and not o.animation_data and not o.constraints and not o.modifiers and not o.keys()for o in objs.values()),'Pristine factory geometry/session required')
def opened_exact(blend):
 autoexec_off()
 expect(bool(bpy.data.filepath) and Path(bpy.data.filepath).resolve(strict=True)==blend,'Actual opened source differs from exact reviewed file')
def empty_reset():
 bpy.ops.wm.read_factory_settings(use_empty=True);autoexec_off()
 expect(not bpy.data.filepath and not bpy.context.scene.objects and not bpy.data.objects and not bpy.data.libraries and not bpy.data.texts and not bpy.data.actions,'Cold empty factory isolation failed')
def inputs(args):
 blend,bs,mapping,ms,witness,ws,out=args
 blend=path(blend,True);mapping=path(mapping,True);witness=path(witness,True)
 expect(len({blend,mapping,witness})==3,'Choose distinct source, mapping, witness files')
 exact(read(blend,PIN_LIMIT),bs);exact(read(mapping,1024*1024),ms);w=read(witness,JSON_LIMIT);exact(w,ws)
 doc=document(w);verify_source(doc)
 expect(doc['source_mode']=='actual_blender_connected_skin' and doc['source_blend_sha256']==bs and doc['mapping_sha256']==ms,'Actual reviewed saved source/mapping witness required')
 return blend,bs,mapping,ms,witness,ws,Path(out).absolute(),doc
def recapture(blend,bs,mapping,ms,witness,ws,temp):
 target=temp/'actual-rederived-source.json';oldargv=sys.argv
 try:
  sys.argv=[str(HERE/'capture_connected_skin_source.py'),'--',str(blend),bs,str(mapping),ms,str(target)]
  capture_main()
 finally:sys.argv=oldargv
 opened_exact(blend);bpy.context.view_layer.update()
 current=read(target,JSON_LIMIT);exact(current,ws)
 expect(current==read(witness,JSON_LIMIT),'Actual connected source witness differs from reviewed input')
 return document(current)
def identity(m):return all(abs(m[i][j]-float(i==j))<=1e-7 for i in range(4)for j in range(4))
def no_custom_props(value,label):
 keys=getattr(value,'keys',None)
 if keys is None:return
 try:actual=list(keys())
 except TypeError as e:
  expect('support IDProperties' in str(e),'Unexpected nested custom property inspection failure: '+label);return
 expect(not actual,'Nested custom properties/dependency refused: '+label)
def local_single(data):
 return not data.library and data.users-int(data.use_fake_user)==1 and not data.animation_data and not data.keys()
def armature_lbs(o,rig):
 expect(len(o.modifiers)==1 and o.modifiers[0].type=='ARMATURE','One actual armature modifier required')
 mod=o.modifiers[0]
 expect(mod.object==rig and mod.use_vertex_groups and not mod.use_deform_preserve_volume and not mod.use_bone_envelopes and not mod.vertex_group and not mod.invert_vertex_group and not mod.use_multi_modifier and mod.show_viewport and mod.show_render,'Ordinary unmasked vertex LBS only; resolve DQ/envelopes/multi/hidden modifier')
def rig_state(rig):
 expect(rig.type=='ARMATURE' and rig.mode=='OBJECT' and not rig.library and local_single(rig.data) and rig.parent is None and identity(rig.matrix_world) and identity(rig.matrix_basis) and not rig.animation_data and not rig.constraints and not rig.modifiers and not rig.keys(),'Resolve local single-user rig, Object Mode transform/animation/constraints/custom props')
 expect(rig.data.pose_position=='POSE','Explicit actual neutral pose required (no hidden REST display fallback)')
 for col in rig.data.collections_all:no_custom_props(col,'armature bone collection '+col.name)
 rows=[]
 for b in rig.data.bones:
  p=rig.pose.bones[b.name]
  expect(b.use_deform and b.bbone_segments==1 and b.inherit_scale=='FULL' and b.use_inherit_rotation and b.use_local_location and not b.keys() and not p.keys() and not p.constraints and identity(p.matrix_basis) and p.custom_shape is None,'Resolve nonordinary rigid deform bone/control/constraint/custom shape')
  expect(all(abs(p.matrix[i][j]-b.matrix_local[i][j])<=2e-5 for i in range(4)for j in range(4)),'Actual neutral posed bone matrix differs from rest')
  rows.append({'name':b.name,'parent':b.parent.name if b.parent else None,'matrix_local':[list(x)for x in b.matrix_local],'use_deform':b.use_deform,'head_local':list(b.head_local),'tail_local':list(b.tail_local),'bbone_segments':b.bbone_segments,'inherit_scale':b.inherit_scale,'use_inherit_rotation':b.use_inherit_rotation,'use_local_location':b.use_local_location})
 return rows
def neutral_shape(m):
 if m.shape_keys:
  keys=m.shape_keys;expect(local_single(keys) and keys.use_relative and keys.key_blocks[0].name=='Basis','Local single-user neutral relative shape keys required')
  base=keys.key_blocks[0]
  expect(all(not k.mute and not k.vertex_group and k.value==0 and k.relative_key==base and math.isfinite(k.slider_min) and math.isfinite(k.slider_max)for k in list(keys.key_blocks)[1:]),'Unmasked unmuted neutral Basis-relative source targets required')
def shape_metadata(m):
 neutral_shape(m)
 return [{'name':k.name,'relative_key':k.relative_key.name,'slider_min':float(k.slider_min),'slider_max':float(k.slider_max),'interpolation':k.interpolation,'mute':bool(k.mute),'vertex_group':k.vertex_group}for k in list(m.shape_keys.key_blocks)[1:]]if m.shape_keys else []
def material_guard(mat):
 expect(mat and not mat.library and not mat.animation_data and not mat.keys(),'Local static explicit source role material required')
 expect(mat.use_nodes or mat.node_tree is None,'Dormant material node tree refused; remove unreviewed hidden graph before role split')
 if mat.use_nodes:
  expect(not mat.node_tree.animation_data,'Unsupported animated material')
  no_custom_props(mat.node_tree,'material node tree '+mat.name)
  # Geometry-role handoff is intentionally texture-free; reviewed pigment
  # binding belongs to a separate export. Never pack unrelated private guides.
  nodes=list(mat.node_tree.nodes);links=list(mat.node_tree.links)
  for node in nodes:
   no_custom_props(node,'material node '+node.name)
   for socket in list(node.inputs)+list(node.outputs):no_custom_props(socket,'material node socket '+socket.name)
  expect({n.type for n in nodes}<={'OUTPUT_MATERIAL','BSDF_PRINCIPLED'} and len(nodes)==2 and len(links)==1 and links[0].from_node.type=='BSDF_PRINCIPLED' and links[0].to_node.type=='OUTPUT_MATERIAL' and links[0].from_socket.name=='BSDF' and links[0].to_socket.name=='Surface','Unreviewed image/group/script or dependency material; stage simple geometry-only role material first')
def material_state(mat):
 material_guard(mat)
 def value(x):
  if x is None or isinstance(x,(str,int,float,bool)):return x
  return [value(y)for y in x]
 result={'name':mat.name,'use_nodes':mat.use_nodes,'diffuse_color':list(mat.diffuse_color),'roughness':float(mat.roughness),'metallic':float(mat.metallic)}
 if mat.use_nodes:
  result['nodes']=[{'type':n.type,'name':n.name,'inputs':[[q.identifier,value(q.default_value)]for q in n.inputs if hasattr(q,'default_value')]}for n in mat.node_tree.nodes]
  result['links']=[[l.from_node.name,l.from_socket.identifier,l.to_node.name,l.to_socket.identifier]for l in mat.node_tree.links]
 return result
def expected_ledger(doc,m):
 m.calc_loop_triangles();expect(len(m.loop_triangles)==len(doc['triangles']),'Source triangle witness count changed')
 result={}
 for role in ROLE_NAMES:
  desc=doc['role_map'][role];ordinals=[i for i,t in enumerate(doc['triangles'])if t['role']==role]
  ids=sorted({c['vertex']for i in ordinals for c in doc['triangles'][i]['corners']});local={v:i for i,v in enumerate(ids)}
  rows=[]
  for k in ordinals:
   t=m.loop_triangles[k];w=doc['triangles'][k];vs=list(t.vertices);ls=list(t.loops)
   expect(vs==[c['vertex']for c in w['corners']],'Re-derived source corner indices changed')
   rows.append({'source_triangle':k,'source_loop_corners':ls,'source_vertices':vs,'split_vertices':[local[i]for i in vs]})
  result[role]={'node':desc['node'],'source_vertices':ids,'triangles':rows}
 return result
def source_mesh(doc):
 obj=bpy.data.objects[doc['source_object']];rig=bpy.data.objects[doc['rig_object']];m=obj.data
 expect(obj.type=='MESH' and obj.mode=='OBJECT' and not obj.library and local_single(m) and not obj.animation_data and not obj.constraints and obj.parent==rig and obj.parent_type=='OBJECT' and identity(obj.matrix_world) and identity(obj.matrix_basis) and identity(obj.matrix_parent_inverse) and not obj.keys(),'Source must be neutral local single-user connected artist mesh in Object Mode, no object custom props')
 expect(not bpy.data.use_autopack,'Refuse source with Auto Pack enabled')
 armature_lbs(obj,rig);neutral_shape(m)
 for s in obj.material_slots:material_guard(s.material)
 state=rig_state(rig)
 expect({x['name'] for x in state}==set(doc['bone_names']),'Source bone palette differs')
 return obj,rig,m,state
def build(obj,rig,m,doc,scene):
 m.calc_loop_triangles()
 expect(len(m.loop_triangles)==len(doc['triangles']),'Source triangle witness order mismatch')
 ledger={};pieces=[]
 for role in ROLE_NAMES:
  desc=doc['role_map'][role];name=desc['node']
  # Exact role node identity may overlap another source object in source
  # scene. Never rename the source; refuse until an artist explicitly chooses
  # an independent source name and unused canonical output names.
  expect(bpy.data.objects.get(name) is None,'Output role node name already occupied: '+name)
  ordinals=[i for i,t in enumerate(doc['triangles']) if t['role']==role]
  ids=sorted({c['vertex']for i in ordinals for c in doc['triangles'][i]['corners']});local={v:i for i,v in enumerate(ids)}
  faces=[];corners=[];trirows=[]
  for k in ordinals:
   t=m.loop_triangles[k];w=doc['triangles'][k];vs=tuple(t.vertices);ls=tuple(t.loops)
   expect(vs==tuple(c['vertex']for c in w['corners']) and obj.material_slots[t.material_index].material.name==desc['material'],'Actual triangle role/owner differs from source witness')
   face=tuple(local[v]for v in vs);faces.append(face);corners.extend(ls)
   trirows.append({'source_triangle':k,'source_loop_corners':list(ls),'source_vertices':list(vs),'split_vertices':list(face)})
  expect(bpy.data.meshes.get(name+'_ArtistSemanticSplit') is None,'Output semantic mesh data name already occupied: '+name)
  mesh=bpy.data.meshes.new(name+'_ArtistSemanticSplit');mesh.from_pydata([m.vertices[i].co for i in ids],[],faces);mesh.update()
  o=bpy.data.objects.new(name,mesh);scene.collection.objects.link(o);o.parent=rig;o.matrix_world=Matrix.Identity(4)
  o['fate_unsigned_connected_skin_split']=True;o['fate_art_staged']=False;o['fate_connected_source_role']=role
  mat=bpy.data.materials[desc['material']];mesh.materials.append(mat);uv=mesh.uv_layers.new(name=m.uv_layers.active.name);uv.active_render=True
  norms=[]
  for p,row in zip(mesh.polygons,trirows,strict=True):
   expect(tuple(p.vertices)==tuple(row['split_vertices']),'Split polygon index order changed')
   p.use_smooth=True
   for li,src_li in zip(p.loop_indices,row['source_loop_corners'],strict=True):
    uv.data[li].uv=m.uv_layers.active.data[src_li].uv;norms.append(m.corner_normals[src_li].vector.copy())
  mesh.normals_split_custom_set(norms)
  for group in sorted({k for i in ids for k in doc['vertices'][i]['weights']}):
   dst=o.vertex_groups.new(name=group)
   for j,i in enumerate(ids):
    w=doc['vertices'][i]['weights'].get(group,0.)
    if w>0:dst.add([j],w,'REPLACE')
  if m.shape_keys:
   base=o.shape_key_add(name='Basis')
   for name in doc['target_names']:
    src=m.shape_keys.key_blocks[name];key=o.shape_key_add(name=name)
    key.slider_min=src.slider_min;key.slider_max=src.slider_max;key.interpolation=src.interpolation;key.value=0
    for j,i in enumerate(ids):key.data[j].co=src.data[i].co
  mod=o.modifiers.new('Exact source rig','ARMATURE');mod.object=rig
  pieces.append(o);ledger[role]={'node':desc['node'],'source_vertices':ids,'triangles':trirows}
 return pieces,ledger
def source_role_rows(scene,doc,ledger,rig,expected_shape):
 # Independently check actual saved split object geometry and triangle/corner
 # provenance using the canonical source witness, not a regeneration of mesh.
 from verify_connected_skin_split import UV_EPS,SOURCE_NORMAL_EPS,EPS_WEIGHT,EPS_DELTA,delta_close,weights_close
 from capture_connected_skin_source import native,f32
 expect(set(o.name for o in scene.objects)=={rig.name}|{doc['role_map'][k]['node']for k in ROLE_NAMES} and set(scene.keys())=={'fate_signed_runtime','fate_art_stageable'} and not scene.get('fate_signed_runtime') and not scene.get('fate_art_stageable'),'Unexpected split library scene objects/flags')
 for role,row in ledger.items():
  o=scene.objects[row['node']];m=o.data;desc=doc['role_map'][role];ids=row['source_vertices']
  expect(o.type=='MESH' and o.mode=='OBJECT' and not o.library and local_single(m) and not o.animation_data and not o.constraints and o.parent==rig and o.parent_type=='OBJECT' and identity(o.matrix_world) and identity(o.matrix_basis) and identity(o.matrix_parent_inverse) and set(o.keys())=={'fate_unsigned_connected_skin_split','fate_art_staged','fate_connected_source_role'} and o.get('fate_unsigned_connected_skin_split') and not o.get('fate_art_staged') and o.get('fate_connected_source_role')==role,'Split source object role/rig mismatch')
  armature_lbs(o,rig);expect(shape_metadata(m)==expected_shape,'Split source shape metadata differs')
  expect(len(m.vertices)==len(ids) and len(set(ids))==len(ids) and len(m.materials)==1 and m.materials[0].name==desc['material'] and len(m.uv_layers)==1,'Split source vertex/material/UV ownership mismatch')
  material_guard(m.materials[0]);uv=m.uv_layers.active
  names=[k.name for k in m.shape_keys.key_blocks][1:] if m.shape_keys else []
  expect(names==doc['target_names'],'Split source target catalog mismatch')
  for j,id in enumerate(ids):
   v=m.vertices[j];w=doc['vertices'][id];expect(native(v.co)==w['position'],'Split source vertex differs from canonical actual source')
   weights={o.vertex_groups[g.group].name:float(g.weight)for g in v.groups if g.weight>0};expect(set(weights)==set(w['weights']) and weights_close(weights,w['weights']),'Split source named weights differ')
   for name in names:
    key=m.shape_keys.key_blocks[name];expect(key.value==0 and key.relative_key==m.shape_keys.key_blocks[0] and delta_close(native(key.data[j].co-v.co),w['targets'][name],EPS_DELTA),'Split source morph delta differs')
  m.calc_loop_triangles();expect(len(m.loop_triangles)==len(row['triangles']),'Split source triangle count mismatch')
  seen=set()
  for t,l in zip(m.loop_triangles,row['triangles'],strict=True):
   k=l['source_triangle'];w=doc['triangles'][k];expect(k not in seen and w['role']==role and list(t.vertices)==l['split_vertices'] and [ids[j]for j in t.vertices]==l['source_vertices']==[c['vertex']for c in w['corners']],'Split source oriented triangle lineage differs');seen.add(k)
   for li,c in zip(t.loops,w['corners'],strict=True):
    expect(delta_close([f32(uv.data[li].uv[0]),f32(1.-uv.data[li].uv[1])],c['uv'],UV_EPS),'Split source UV corner differs')
    expect(delta_close(native(m.corner_normals[li].vector),c['normal'],SOURCE_NORMAL_EPS),'Split source normal corner differs')
  expect(seen=={i for i,t in enumerate(doc['triangles'])if t['role']==role},'Incomplete split source triangle coverage')
 return True
def library_inventory(lib):
 # Inspect physical staging library without appending any data. ID dependency
 # traversal must not drag private or unrelated owners.
 inventory={}
 with bpy.data.libraries.load(str(lib),link=False)as(src,dst):
  for k in sorted(k for k in dir(src)if not k.startswith('_')):
   v=getattr(src,k)
   if isinstance(v,(tuple,list)):
    expect(all(isinstance(x,str)for x in v) and len(v)==len(set(v)),'Unexpected library inventory rows: '+k)
    inventory[k]=sorted(v)
 return inventory
def check_inventory(inventory,allowed,optional):
 expect(set(allowed)<=set(inventory),'Cannot independently inspect all required library owner types')
 expect('images' in inventory and 'texts' in inventory and 'actions' in inventory and 'node_groups' in inventory and 'collections' in inventory,'Cannot independently inspect private/library dependency types')
 for k,v in inventory.items():
  actual=set(v)
  if k in allowed:expect(actual==allowed[k],'Unexpected library inventory '+k)
  elif k in optional:expect(actual==optional[k],'Unexpected library inventory '+k)
  else:expect(not actual,'Unexpected/private library dependency '+k)
def inspect_library(lib,scene,rig,pieces):
 allowed={'scenes':{scene.name},'objects':{rig.name}|{o.name for o in pieces},'armatures':{rig.data.name},'meshes':{o.data.name for o in pieces},'materials':{m.name for o in pieces for m in o.data.materials}}
 optional={'shape_keys':{o.data.shape_keys.name for o in pieces if o.data.shape_keys}}
 inventory=library_inventory(lib);check_inventory(inventory,allowed,optional)
 return inventory
def cold_preappend_inventory(lib,doc,rig,receipt):
 # The source is still open and independently rederived, not the output.
 # Refuse all unexpected owners and dependencies before appending any IDs.
 allowed={'scenes':{SCENE_NAME},'objects':{rig.name}|{doc['role_map'][k]['node']for k in ROLE_NAMES},'armatures':{rig.data.name},'meshes':{doc['role_map'][k]['node']+'_ArtistSemanticSplit'for k in ROLE_NAMES},'materials':{doc['role_map'][k]['material']for k in ROLE_NAMES}}
 recorded=receipt['library_inventory'];keys=recorded.get('shape_keys',[])
 expect('shape_keys' not in recorded or len(keys)==(3 if doc['target_names'] else 0),'Unexpected recorded shape-key dependency inventory')
 actual=library_inventory(lib);check_inventory(actual,allowed,{'shape_keys':set(keys)})
 expect(actual==recorded,'Cold pre-append independent library inventory differs')
 return actual
def texture_free_glb(raw):
 g=GLB(raw)
 expect(not g.doc.get('images') and not g.doc.get('textures') and not g.doc.get('samplers'),'Unexpected GLB image/texture/sampler dependency')
 return True
def verify_export_scene(doc,raw,rig_rows):
 # Actual selected GLB must contain only the new named active scene and its
 # exact one rig graph. Blender selection alone does not scope other scenes.
 g=GLB(raw);d=g.doc
 expect(len(d.get('scenes',[]))==1 and d.get('scene',0)==0 and d['scenes'][0].get('name')==SCENE_NAME,'Expected exactly one named active output GLB scene')
 nodes=d['nodes'];names=[n.get('name')for n in nodes]
 roles={doc['role_map'][k]['node']for k in ROLE_NAMES};bones={b['name']for b in rig_rows};rig=doc['rig_object'];expected=roles|bones|{rig}
 expect(len(expected)==len(roles)+len(bones)+1 and len(names)==len(set(names)) and set(names)==expected,'Unexpected/duplicate active-scene GLB rig/role nodes')
 lookup={n:i for i,n in enumerate(names)};ri=lookup[rig]
 expect(d['scenes'][0].get('nodes')==[ri],'Actual GLB scene must have only the reviewed rig root')
 parents={}
 for i,n in enumerate(nodes):
  for child in n.get('children',[]):
   expect(type(child)is int and 0<=child<len(nodes) and child not in parents and child!=i,'Invalid/duplicate actual GLB node parent')
   parents[child]=i
 expect(set(parents)==set(range(len(nodes)))-{ri},'Actual GLB has disconnected/additional root graph')
 for b in rig_rows:
  expect(parents[lookup[b['name']]]==lookup[b['parent'] if b['parent'] else rig],'Actual GLB bone graph differs from explicit source hierarchy')
 meshes=d.get('meshes',[]);skins=d.get('skins',[])
 expect(len(meshes)==3 and len(skins)==1,'Current native skin split requires exactly three roles and one common skin palette')
 expect(set(skins[0]['joints'])=={lookup[b]for b in bones}and len(skins[0]['joints'])==len(bones),'Actual common skin joint ownership differs')
 expect({n.get('name')for n in nodes if 'mesh' in n}==roles and {n.get('name')for n in nodes if 'skin' in n}==roles,'Unexpected actual GLB mesh/skin owner')
 expect({nodes[lookup[k]]['mesh']for k in roles}==set(range(3)) and all(nodes[lookup[k]]['skin']==0 and parents[lookup[k]]==ri and not nodes[lookup[k]].get('children')for k in roles),'Actual three role owners do not share one direct rig skin')
 return {'scene':SCENE_NAME,'scene_count':1,'rig':rig,'rig_graph_node_count':len(nodes),'bone_count':len(bones),'skin_count':1,'role_nodes':sorted(roles),'source_scene_excluded':True}
def rehash(blend,bs,mapping,ms,witness,ws):
 exact(read(blend,PIN_LIMIT),bs);exact(read(mapping,1024*1024),ms);exact(read(witness,JSON_LIMIT),ws)
def create(args):
 blend,bs,mapping,ms,witness,ws,out,doc=inputs(args);out=path(out,False)
 expect(out.parent.is_dir(),'Existing private destination parent required')
 temp=Path(tempfile.mkdtemp(prefix='.fate-connected-split-',dir=out.parent))
 try:
  doc=recapture(blend,bs,mapping,ms,witness,ws,temp);obj,rig,m,rs=source_mesh(doc)
  expect(bpy.data.scenes.get(SCENE_NAME) is None,'Role output scene name already occupied')
  scene=bpy.data.scenes.new(SCENE_NAME);scene['fate_signed_runtime']=False;scene['fate_art_stageable']=False
  scene.collection.objects.link(rig)
  materials={k:material_state(bpy.data.materials[doc['role_map'][k]['material']])for k in ROLE_NAMES};shape_meta=shape_metadata(m)
  pieces,ledger=build(obj,rig,m,doc,scene);expect(ledger==expected_ledger(doc,m),'Split actual corner ledger differs from independent source rederive')
  bpy.context.window.scene=scene;bpy.context.view_layer.update()
  expect(rig_state(rig)==rs and source_role_rows(scene,doc,ledger,rig,shape_meta),'Role output changed rig or source rows')
  # Save only this new local scene and dependencies, not the source scene or
  # its cameras, images, reference work, or unreviewed unrelated objects.
  lib=temp/'split-artist-library.blend';bpy.data.libraries.write(str(lib),{scene},fake_user=True,compress=True)
  inventory=inspect_library(lib,scene,rig,pieces)
  rehash(blend,bs,mapping,ms,witness,ws)
  bpy.ops.object.select_all(action='DESELECT')
  for o in [rig]+pieces:o.select_set(True)
  bpy.context.view_layer.objects.active=rig
  excluded_scene_names=sorted(sc.name for sc in bpy.data.scenes if sc!=scene)
  expect(bpy.context.scene==scene and obj.name not in scene.objects and set(o.name for o in bpy.context.selected_objects)=={rig.name}|{o.name for o in pieces} and excluded_scene_names,'Expected exact selected active output with dormant source scene retained')
  glb=temp/'split.glb';bpy.ops.export_scene.gltf(filepath=str(glb),export_format='GLB',use_selection=True,use_active_scene=True,export_animations=False,export_morph=True,export_morph_normal=False,export_morph_tangent=False,export_skins=True,export_yup=True)
  raw=read(glb,128*1024*1024);texture_free_glb(raw);scene_review=verify_export_scene(doc,raw,rs);review=verify(doc,raw)
  expect(rig_state(rig)==rs and source_role_rows(scene,doc,ledger,rig,shape_meta),'Actual GLB export changed artist split state')
  rehash(blend,bs,mapping,ms,witness,ws)
  receipt={'schema':1,'kind':'actual_unsigned_artist_connected_skin_split','source_blend_sha256':bs,'mapping_sha256':ms,'source_witness_sha256':ws,'split_blend_sha256':sha(read(lib,PIN_LIMIT)),'split_glb_sha256':sha(raw),'source_rig_state':rs,'source_rig_state_sha256':digest(rs),'source_material_states':materials,'source_material_states_sha256':digest(materials),'source_shape_metadata':shape_meta,'source_shape_metadata_sha256':digest(shape_meta),'semantic_corner_ledger':ledger,'semantic_corner_ledger_sha256':digest(ledger),'actual_split_verify':review,'actual_glb_scene_ownership':scene_review,'excluded_scene_count_at_export':len(excluded_scene_names),'library_inventory':inventory,'library_inventory_sha256':digest(inventory),'glb_texture_free':True,'native_rest_ibm_verified':False,'native_cook_verified':False,'signed_runtime':False,'visual_accepted':False}
  (temp/'receipt.json').write_text(json.dumps(receipt,sort_keys=True,indent=2,allow_nan=False)+'\n')
  expect(not out.exists() and not out.is_symlink(),'Output appeared during review')
  temp.rename(out);print('Actual unsigned artist semantic split:',review['source_vertex_count'],review['source_triangles'])
 finally:
  if temp.exists():shutil.rmtree(temp)
def cold(args):
 blend,bs,mapping,ms,witness,ws,out,doc=inputs(args)
 expect(out.is_dir() and not out.is_symlink() and out.resolve(strict=True)==out,'Choose existing private canonical output directory')
 lib=path(out/'split-artist-library.blend',True);glb=path(out/'split.glb',True);rp=path(out/'receipt.json',True);new=path(out/'cold.json',False)
 initial=read(rp,JSON_LIMIT);r=document(initial)
 expect(r['source_blend_sha256']==bs and r['mapping_sha256']==ms and r['source_witness_sha256']==ws,'Existing output source pins differ')
 exact(read(lib,PIN_LIMIT),r['split_blend_sha256']);raw=read(glb,128*1024*1024);exact(raw,r['split_glb_sha256'])
 expect(digest(r['source_rig_state'])==r['source_rig_state_sha256'] and digest(r['source_material_states'])==r['source_material_states_sha256'] and digest(r['source_shape_metadata'])==r['source_shape_metadata_sha256'] and digest(r['library_inventory'])==r['library_inventory_sha256'] and r['glb_texture_free'] is True and digest(r['semantic_corner_ledger'])==r['semantic_corner_ledger_sha256'],'Existing ledger/rig/material receipt mismatch')
 with tempfile.TemporaryDirectory(prefix='.fate-connected-cold-',dir=out.parent)as t:
  current=recapture(blend,bs,mapping,ms,witness,ws,Path(t));obj,source_rig,m,rs=source_mesh(current)
  expect(rs==r['source_rig_state'] and texture_free_glb(raw) and shape_metadata(m)==r['source_shape_metadata'] and expected_ledger(current,m)==r['semantic_corner_ledger'] and {k:material_state(bpy.data.materials[current['role_map'][k]['material']])for k in ROLE_NAMES}==r['source_material_states'] and verify_export_scene(current,raw,rs)==r['actual_glb_scene_ownership'] and verify(current,raw)==r['actual_split_verify'],'Cold source or actual GLB witness changed')
  cold_preappend_inventory(lib,current,source_rig,r)
  # Use isolated fresh empty Blender file before appending only the output
  # scene. Never overwrite original or the existing output .blend.
  empty_reset()
  with bpy.data.libraries.load(str(lib),link=False)as(src,dst):
   expect(src.scenes==[SCENE_NAME] and not src.images,'Unexpected library scenes/image dependencies');dst.scenes=[SCENE_NAME]
  scene=dst.scenes[0];bpy.context.window.scene=scene;bpy.context.view_layer.update()
  rig=scene.objects.get(current['rig_object'])
  expect(rig and rig_state(rig)==rs and source_role_rows(scene,current,r['semantic_corner_ledger'],rig,r['source_shape_metadata']),'Cold split artist library mismatch')
  pieces=[scene.objects[current['role_map'][k]['node']]for k in ROLE_NAMES]
  expect(inspect_library(lib,scene,rig,pieces)==r['library_inventory'],'Cold independent library inventory differs')
  expect(len(scene.objects)==4 and {k:material_state(scene.objects[current['role_map'][k]['node']].data.materials[0])for k in ROLE_NAMES}==r['source_material_states'],'Unexpected artist library objects/materials')
 rehash(blend,bs,mapping,ms,witness,ws);exact(read(lib,PIN_LIMIT),r['split_blend_sha256']);exact(read(glb,128*1024*1024),r['split_glb_sha256']);expect(read(rp,JSON_LIMIT)==initial,'Receipt changed')
 with new.open('x')as f:json.dump({'cold_exact':True,'source_witness_sha256':ws,'receipt_sha256':sha(initial),'split_blend_sha256':r['split_blend_sha256'],'split_glb_sha256':r['split_glb_sha256'],'native_rest_ibm_verified':False,'visual_accepted':False,'signed_runtime':False},f,indent=2);f.write('\n')
 print('Actual independent cold unsigned semantic split verified')
def main():
 isolated();a=sys.argv[sys.argv.index('--')+1:];expect(len(a)==8 and a[0] in ('create','cold'),'Usage: create/cold SOURCE.blend SHA MAPPING SHA WITNESS SHA OUT')
 (create if a[0]=='create' else cold)(a[1:])
if __name__=='__main__':main()
