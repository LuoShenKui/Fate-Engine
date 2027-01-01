"""Nonstageable editable working copy of one verified original signed Fate GLB.
No art changes, no production export, no external reference or source asset mutation.
Use Blender --factory-startup -b --disable-autoexec -t 1; create and cold are separate processes.
"""
import bpy,sys,hashlib,json,math,struct
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import diagnose_corner_bijection as corner
MARK='fate_art_studio_owned'
def need(c,m):
 if not c:raise ValueError(m)
def sha(p):return corner.sha(p)
def destination(out,create):
 out=Path(out)
 need(out.is_absolute() and out.name not in ('','.','..') and out.parent.is_dir() and
      out.parent.resolve(strict=True)==out.parent,
      'Output requires an absolute canonical existing parent, not a symlink')
 need(not out.is_symlink(),'Symlink workspace refused')
 if create:need(not out.exists(),'Output directory must be new')
 else:need(out.is_dir() and out.resolve(strict=True)==out,'Cold requires canonical private workspace directory')
 return out
def exclusive_json(path,record):
 payload=json.dumps(record,indent=2,allow_nan=False)+'\n'
 with path.open('x',encoding='utf-8') as f:f.write(payload)

def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def rows(x):return [[float(v) for v in a] for a in x]
def snapshot(scene):
 out={}
 for o in sorted(scene.objects,key=lambda o:o.name):
  if o.type not in ('MESH','ARMATURE','EMPTY'):continue
  if o.get('fate_workspace_camera') or o.get('fate_workspace_note'):continue
  r={'type':o.type,'parent':o.parent.name if o.parent else None,'parent_type':o.parent_type,'parent_bone':o.parent_bone,'matrix_basis':rows(o.matrix_basis),'matrix_world':rows(o.matrix_world),'modifiers':[(x.name,x.type,x.object.name if x.type=='ARMATURE' and x.object else None) for x in o.modifiers]}
  if o.type=='MESH':
   m=o.data
   r.update(vertices=len(m.vertices),polygons=len(m.polygons),uv_layers=[a.name for a in m.uv_layers],materials=[m.name if m else None for m in m.materials],named_vertex_groups=[g.name for g in o.vertex_groups])
   r['mesh_digest']=digest({'positions':[list(v.co) for v in m.vertices],'faces':[list(f.vertices) for f in m.polygons], 'face_material':[f.material_index for f in m.polygons],'weights':[[(x.group,float(x.weight)) for x in v.groups] for v in m.vertices], 'uv':{a.name:[list(x.uv) for x in a.data] for a in m.uv_layers},'keys':[{'name':k.name,'value':k.value,'relative':k.relative_key.name if k.relative_key else None,'positions':[list(v.co) for v in k.data]} for k in m.shape_keys.key_blocks] if m.shape_keys else []})
   r['shape_keys']=[k.name for k in m.shape_keys.key_blocks] if m.shape_keys else []
  if o.type=='ARMATURE':
   r['bones']=[{'name':b.name,'parent':b.parent.name if b.parent else None,'matrix':rows(b.matrix_local),'deform':b.use_deform} for b in o.data.bones]
  out[o.name]=r
 return out
def group(o):
 n=o.name.lower()
 if o.type=='ARMATURE' or o.type=='EMPTY':return 'RIG'
 if 'hair' in n or 'bob' in n or 'lock' in n or 'fringe' in n:return 'HAIR'
 if any(x in n for x in ['eye','lid','brow','lash','noseinterior','mouth']):return 'EYE_AND_FEATURES'
 if 'head_base' in n or 'ear' in n:return 'HEAD_SKIN'
 return 'NECK_BODY_APPAREL'
def safe(scene):
 need(not bpy.data.use_autopack,'Auto Pack must remain off')
 need(scene.get('fate_workspace_stageable') is False or scene.get('fate_workspace_stageable')==0,'Draft must not be stageable')
 need(not any(o.name=='FATE_HEAD_REST_FRAME' for o in scene.objects),'Verified stage frame cannot be present')
 for o in scene.objects:
  need(not o.get('fate_art_staged') and not o.get('fate_art_export_node') and not o.get('fate_art_material_role'),'Unexpected stage role')
  if o.type in ('MESH','ARMATURE','EMPTY'):need(o.get(MARK),'Imported owner must be non-stageable')
 need(len([o for o in scene.objects if o.type=='CAMERA'])==3,'Need three review cameras')
 for c in scene.collection.children:need(not c.hide_viewport and not c.hide_render,'Keep artist groups visible/editable')
def verify_glb_inventory(src,before):
 d,access=corner.gltf_read(src)
 owners={n['name']:d['meshes'][n['mesh']] for n in d['nodes'] if 'mesh' in n}
 need(set(owners)=={k for k,r in before.items() if r['type']=='MESH'},'Imported mesh node identities changed (or importer helper present)')
 for name,m in owners.items():
  need(len(m['primitives'])==1,'Unexpected multi-primitive original mesh')
  q=m['primitives'][0];r=before[name]
  need(q.get('mode',4)==4 and r['vertices']==len({x[0] for x in access(q['indices'])}) and r['polygons']*3==d['accessors'][q['indices']]['count'],'Imported vertex/triangle inventory mismatch: '+name)
  need(r['materials']==[d['materials'][q['material']]['name']],'Imported material slot identity mismatch: '+name)
  need(len(r['uv_layers'])==sum(k.startswith('TEXCOORD_') for k in q['attributes']),'Imported UV stream inventory mismatch: '+name)
  expected=m.get('extras',{}).get('targetNames',[])
  need(r['shape_keys'][1:]==expected and bool(r['shape_keys'])==bool(expected),'Imported morph identity mismatch: '+name)
 bones={d['nodes'][j]['name'] for sk in d['skins'] for j in sk['joints']}
 actual={b['name'] for r in before.values() if r['type']=='ARMATURE' for b in r['bones']}
 need(actual==bones,'Imported named bone palette mismatch')
 return {'actual_glb_mesh_owners':len(owners),'actual_glb_named_bones':len(bones),'actual_glb_morph_targets':sum(len(m.get('extras',{}).get('targetNames',[])) for m in owners.values()),'inventory_match':True}
def create(src,pin,out):
 corner.fresh_background()
 src=corner.pinned_source(src,pin);out=destination(out,True)
 corner.reset_fresh_background()
 bpy.ops.import_scene.gltf(filepath=str(src),disable_bone_shape=True)
 s=bpy.context.scene;bpy.context.view_layer.update()
 before=snapshot(s)
 inventory=verify_glb_inventory(src,before)
 corner_before=corner.verify(src,s)
 need('Fate_Head_Base_v01' in before and before['Fate_Head_Base_v01']['type']=='MESH' and before['Fate_Head_Base_v01']['vertices']==2502,'Real original head required')
 heads=[o for o in s.objects if o.type=='ARMATURE' and 'Fate_Head' in o.data.bones]
 need(len(heads)==1,'Need original single head rig')
 arm=heads[0];p=arm.matrix_world@arm.data.bones['Fate_Head'].head_local
 # glTF +Y up,+Z front becomes Blender +Z up,-Y front. Native f00 source front.
 target=p+Vector((0,0,.105))
 groupnames=['HEAD_SKIN','EYE_AND_FEATURES','HAIR','NECK_BODY_APPAREL','RIG','GUIDES_EMPTY_UNCALIBRATED','REVIEW_CAMERAS_UNCALIBRATED']
 cols={}
 for name in groupnames:
  c=bpy.data.collections.new('FATE_PRIVATE_ART_'+name);s.collection.children.link(c);cols[name]=c
 for o in list(s.objects):
  if o.name not in before:continue
  c=cols[group(o)]
  for old in list(o.users_collection):old.objects.unlink(o)
  c.objects.link(o);o[MARK]=True;o['fate_art_staged']=False;o['fate_private_original_review_only']=True
  for key in ('fate_art_export_node','fate_art_material_role','fate_art_replace_existing'):
   if key in o:del o[key]
 for angle in (0,45,90):
  q=math.radians(angle);eye=target+Vector((.55*math.sin(q),-.55*math.cos(q),.018))
  name=f'FATE_PRIVATE_REVIEW_{angle:03d}_UNCALIBRATED';d=bpy.data.cameras.new(name);d.type='ORTHO';d.ortho_scale=.51
  o=bpy.data.objects.new(name,d);cols['REVIEW_CAMERAS_UNCALIBRATED'].objects.link(o);o.location=eye;o.rotation_euler=(target-eye).to_track_quat('-Z','Y').to_euler();o['fate_workspace_camera']=True;o['fate_art_staged']=False
  if angle==0:s.camera=o
 s['fate_workspace_stageable']=False;s['fate_workspace_source_sha256']=pin;s['fate_workspace_review_scope']='Imported actual original signed GLB, private editable draft, cameras uncalibrated, no art edit or acceptance, no source reference images.'
 bpy.ops.object.select_all(action='DESELECT');head=bpy.data.objects['Fate_Head_Base_v01'];head.select_set(True);bpy.context.view_layer.objects.active=head
 bpy.context.view_layer.update();after=snapshot(s);need(before==after,'Grouping changed actual imported mesh/rig state')
 safe(s)
 corner_after=corner.verify(src,s);need(corner_before==corner_after,'Grouping changed imported corner ownership')
 out.mkdir(mode=0o700)
 blend=out/'Fate-original-signed-import-ART-DRAFT.blend'
 bpy.ops.wm.save_as_mainfile(filepath=str(blend),compress=True)
 need(sha(src)==pin,'Input source changed')
 rec={'kind':'actual_original_glb_editable_private_import','source_sha256':pin,'blend_sha256':sha(blend),'mesh_rig_state_sha256':digest(after),'objects':after,'glb_inventory':inventory,'oriented_corner_bijection':corner_after,'art_accepted':False,'stageable':False,'camera_calibrated':False,'source_unchanged':True,'material_note':'Preserved imported material slots/maps; Blender glTF shader translation is not native NPR parity.'}
 exclusive_json(out/'receipt.json',rec)
 print('PASS actual original private workspace',len(after),len([r for r in after.values() if r['type']=='MESH']))
def cold(src,pin,out):
 corner.fresh_background()
 src=corner.pinned_source(src,pin);out=destination(out,False)
 recpath=corner.regular(out/'receipt.json')
 blend=corner.regular(out/'Fate-original-signed-import-ART-DRAFT.blend')
 coldpath=out/'cold.json'
 need(not coldpath.exists() and not coldpath.is_symlink(),'Cold receipt already exists')
 need(recpath.stat().st_size<=8*1024*1024,'Cold receipt over budget')
 rec=json.loads(recpath.read_text(encoding='utf-8'))
 receipt_pin=sha(recpath)
 need(rec['kind']=='actual_original_glb_editable_private_import' and
      rec['source_sha256']==corner.ORIGINAL_SHA and rec['art_accepted'] is False and
      rec['stageable'] is False and sha(blend)==rec['blend_sha256'],'Cold immutable pins mismatch')
 bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False)
 bpy.context.view_layer.update();safe(bpy.context.scene);r=snapshot(bpy.context.scene)
 need(bpy.context.scene.get('fate_workspace_source_sha256')==corner.ORIGINAL_SHA,'Cold source scene marker mismatch')
 need(digest(r)==rec['mesh_rig_state_sha256'],'Cold imported state changed')
 need(verify_glb_inventory(src,r)==rec['glb_inventory'],'Cold GLB inventory changed')
 coldcorner=corner.verify(src,bpy.context.scene);need(coldcorner==rec['oriented_corner_bijection'],'Cold oriented corner witness changed')
 need(sha(src)==pin and sha(blend)==rec['blend_sha256'] and sha(recpath)==receipt_pin,'Cold source/workfile/receipt changed')
 exclusive_json(coldpath,{'cold_exact':True,'source_sha256':pin,'blend_sha256':sha(blend),'receipt_sha256':receipt_pin,'state_sha256':digest(r),'stageable':False,'art_accepted':False})
 print('PASS cold original private workspace')
if __name__=='__main__':
 corner.fresh_background()
 args=sys.argv[sys.argv.index('--')+1:]
 need(len(args)==4 and args[0] in ('create','cold'),'Explicit create|cold SOURCE PIN DIRECTORY required')
 mode,src,pin,out=args
 (create if mode=='create' else cold)(Path(src),pin,Path(out))
