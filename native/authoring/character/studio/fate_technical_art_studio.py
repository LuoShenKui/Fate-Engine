"""Fate technical art studio: calibrated artist-owned geometry authoring.
No auto-generated character, no old topology requirement, no private reference pixels in staged exports.
Install via Blender Preferences > Add-ons > Install from Disk, enable Fate Technical Art Studio.
3D View sidebar > Fate Art.
"""
bl_info={"name":"Fate Technical Art Studio","author":"Fate Engine technical art","version":(0,1,0),"blender":(4,3,0),"location":"3D View > Sidebar > Fate Art","category":"3D View"}
import bpy,json,math,hashlib
from pathlib import Path
from mathutils import Matrix,Vector
from bpy.props import StringProperty,FloatProperty,FloatVectorProperty,BoolProperty,EnumProperty,PointerProperty
from bpy.types import Operator,Panel,PropertyGroup
ROLE_ITEMS=[
 ('HeadSkin','Head skin','Closed face/skin geometry'),
 ('EyeSurface','Eye surface','Independent eyeball/eye geometry'),
 ('EyeInk','Eye ink','Authored eyelid ink geometry'),
 ('Brow','Brow','Original brow geometry'),
 ('MouthInk','Mouth ink','Original mouth line geometry'),
 ('HairBase','Hair base','Original cohesive hair volume'),
 ('HairDetail','Hair detail','Original hair detail geometry')]
STATIC_PREFIXES=('FATE_ID_','FATE_BODY_DRAFT_','FATE_EYE_DRAFT_')
EXPRESSION_CHANNELS={'blink':'FATE_EXP_Blink','smile':'FATE_EXP_Smile'}
VIEW_ITEMS=[('front','Front','Orthographic front -Y'),('quarter','45 degrees','Orthographic +45 from front'),('profile','Profile','Orthographic side +X')]
MARKER='fate_art_studio_owned';STUDIO='FATE_ART_STUDIO';CAMCOL='FATE_ART_CAMERAS';REFCOL='FATE_ART_REFERENCES';LANDCOL='FATE_ART_LANDMARKS';FRAME='FATE_HEAD_REST_FRAME'
LANDMARKS={
 'Crown':(0,.04,.50),'Menton':(0,-.12,-.50),'NoseTip':(0,-.31,-.01),
 'Glabella':(0,-.225,.16),'Subnasale':(0,-.255,-.07),'UpperLip':(0,-.235,-.16),'LowerLip':(0,-.23,-.22),
 'Pupil_L':(-.21,-.21,.075),'Pupil_R':(.21,-.21,.075),
 'InnerCanthus_L':(-.08,-.19,.075),'InnerCanthus_R':(.08,-.19,.075),
 'OuterCanthus_L':(-.34,-.16,.095),'OuterCanthus_R':(.34,-.16,.095),
 'Cheek_L':(-.38,-.095,-.08),'Cheek_R':(.38,-.095,-.08),
 'MouthCorner_L':(-.15,-.185,-.19),'MouthCorner_R':(.15,-.185,-.19),
 'Tragus_L':(-.46,.025,.015),'Tragus_R':(.46,.025,.015),
 'JawAngle_L':(-.34,.015,-.31),'JawAngle_R':(.34,.015,-.31)}
def collection(name,parent):
 c=bpy.data.collections.get(name)
 if c is not None and not c.get(MARKER):raise ValueError('Name conflict: '+name)
 if c is None:
  c=bpy.data.collections.new(name);c[MARKER]=True
 if c.name not in parent.children:parent.children.link(c)
 return c
def owned(name):
 o=bpy.data.objects.get(name)
 if o is not None and not o.get(MARKER):raise ValueError('Name conflict: '+name)
 return o
def new_empty(name,col,kind='PLAIN_AXES'):
 o=owned(name)
 if o is None:
  o=bpy.data.objects.new(name,None);col.objects.link(o);o[MARKER]=True
 o.empty_display_type=kind;o.hide_render=True;return o
def camera_name(view):return 'FATE_ART_CAMERA_'+view.upper()
def reference_name(view):return 'FATE_ART_REF_'+view.upper()
def studio(st,scene,landmarks=True):
 root=collection(STUDIO,scene.collection);cameras=collection(CAMCOL,root);references=collection(REFCOL,root);marks=collection(LANDCOL,root)
 target=Vector(st.center);height=st.head_height
 if height<=0:raise ValueError('Head height must be positive')
 for view,yaw in [('front',0),('quarter',45),('profile',90)]:
  name=camera_name(view);o=owned(name)
  if o is None:
   data=bpy.data.cameras.new(name);o=bpy.data.objects.new(name,data);cameras.objects.link(o);o[MARKER]=True
  a=math.radians(yaw);o.location=target+Vector((math.sin(a),-math.cos(a),0))*max(1.,height*6)
  o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
  o.data.type='ORTHO';o.data.ortho_scale=height*st.frame_scale;o.data.clip_start=.005;o.data.clip_end=100.
 if landmarks:
  for name,loc in LANDMARKS.items():
   an='FATE_LM_'+name;old=owned(an);o=new_empty(an,marks,'SPHERE')
   if old is None:o.location=target+Vector(loc)*height
   o.empty_display_size=height*.016;o['fate_landmark']=name;o.show_name=True
 frame=new_empty(FRAME,root,'ARROWS');frame.empty_display_size=height*.18
 if not frame.get('fate_frame_verified'):frame.location=target
 return frame,references
def set_view(ctx,view):
 st=ctx.scene.fate_art_studio;studio(st,ctx.scene,False);ctx.scene.camera=owned(camera_name(view))
 st.active_view=view
 for k,_,_ in VIEW_ITEMS:
  o=owned(reference_name(k))
  if o:o.hide_set(k!=view)
 # UI camera switch, no geometry edits.
 for screen in bpy.data.screens:
  for area in screen.areas:
   if area.type=='VIEW_3D':
    space=area.spaces.active
    if space.region_3d:space.region_3d.view_perspective='CAMERA'
def similarity(m,tol=2e-5):
 arr=[[float(m[i][j]) for j in range(4)] for i in range(4)]
 if not all(math.isfinite(x) for row in arr for x in row):return False
 if any(abs(arr[3][i]-[0,0,0,1][i])>tol for i in range(4)):return False
 A=m.to_3x3();length=[A.col[i].length for i in range(3)];s=sum(length)/3
 if s<1e-7 or A.determinant()<=0:return False
 if any(abs(q-s)>s*tol for q in length):return False
 if any(abs(A.col[i].dot(A.col[j]))>s*s*tol for i in range(3) for j in range(i)):return False
 return True
def mat_rows(m):return [[float(m[i][j]) for j in range(4)] for i in range(4)]
class FATE_ArtSettings(PropertyGroup):
 center:FloatVectorProperty(name='Head center (meters)',size=3,default=(0,0,1.53),subtype='XYZ',unit='LENGTH')
 head_height:FloatProperty(name='Crown-to-chin height',default=.22,min=.05,max=2.,unit='LENGTH')
 frame_scale:FloatProperty(name='Ortho frame / head height',default=1.4,min=1.05,max=5.)
 active_view:EnumProperty(name='View',items=VIEW_ITEMS,default='front')
 reference_path:StringProperty(name='Local reference crop',subtype='FILE_PATH')
 reference_scale:FloatProperty(name='Reference width / frame',default=1.,min=.05,max=10.)
 reference_offset:FloatVectorProperty(name='Reference screen offset (m)',size=2,default=(0,0),subtype='XYZ',unit='LENGTH')
 reference_opacity:FloatProperty(name='Reference opacity',default=.5,min=.05,max=1.)
 destination:StringProperty(name='New output directory',subtype='DIR_PATH')
 role:EnumProperty(name='Material role',items=ROLE_ITEMS,default='HeadSkin')
 node_name:StringProperty(name='Exact stable export node',default='Fate_Head_Base_v01')
 replace_existing:BoolProperty(name='Replace template node (explicit)',default=False)
 expression_channel:EnumProperty(name='Dynamic channel',items=[('blink','Blink','Explicit blink expression'),('smile','Smile','Explicit smile expression')],default='blink')
 expression_target:StringProperty(name='Exact authored shape key')
 template_path:StringProperty(name='Fate template .blend',subtype='FILE_PATH')
class _Base:
 def fail(self,e):self.report({'ERROR'},str(e));return {'CANCELLED'}
class FATE_OT_setup(_Base,Operator):
 bl_idname='fate_art.setup';bl_label='Initialize / update calibrated studio';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:studio(ctx.scene.fate_art_studio,ctx.scene);set_view(ctx,ctx.scene.fate_art_studio.active_view);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_calibrate(_Base,Operator):
 bl_idname='fate_art.calibrate';bl_label='Calibrate center/height from crown and chin';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   a=owned('FATE_LM_Crown');b=owned('FATE_LM_Menton')
   if a is None or b is None:raise ValueError('Initialize landmarks first')
   ca=a.matrix_world.translation;cb=b.matrix_world.translation;h=ca.z-cb.z
   if not .05<=h<=2:raise ValueError('Crown must be above menton; unit expected meters')
   st=ctx.scene.fate_art_studio;st.center=(ca+cb)*.5;st.head_height=h
   studio(st,ctx.scene,False);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_view(_Base,Operator):
 bl_idname='fate_art.view';bl_label='Switch calibrated view'
 view:EnumProperty(items=VIEW_ITEMS)
 def execute(self,ctx):
  try:set_view(ctx,self.view);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_reference(_Base,Operator):
 bl_idname='fate_art.reference';bl_label='Load / align local reference for active view';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   st=ctx.scene.fate_art_studio;_,refs=studio(st,ctx.scene,False)
   p=Path(bpy.path.abspath(st.reference_path)).expanduser()
   if not p.is_file():raise ValueError('Choose a local cropped front, 45° or side reference image')
   image=bpy.data.images.load(str(p),check_existing=True)
   o=new_empty(reference_name(st.active_view),refs,'IMAGE');o.data=image
   cam=owned(camera_name(st.active_view));target=Vector(st.center);d=(cam.location-target).normalized();rq=cam.rotation_euler.to_quaternion()
   o.location=target-d*st.head_height*1.1+rq@Vector((st.reference_offset[0],st.reference_offset[1],0))
   o.rotation_euler=cam.rotation_euler.copy();o.empty_display_size=cam.data.ortho_scale*st.reference_scale
   o.color=(1,1,1,st.reference_opacity);o.show_empty_image_orthographic=True;o.show_empty_image_perspective=False
   o.empty_image_depth='BACK';o.use_empty_image_alpha=True;o.hide_render=True
   # Reference scene object is never tagged/eligible for geometry export;
   # we do not pack or transmit the source image.
   set_view(ctx,st.active_view);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_load_frame(_Base,Operator):
 bl_idname='fate_art.load_head_frame';bl_label='Load Fate_Head rest frame from template';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  imported=[]
  try:
   st=ctx.scene.fate_art_studio;frame,_=studio(st,ctx.scene)
   p=Path(bpy.path.abspath(st.template_path)).expanduser()
   if not p.is_file():raise ValueError('Select the exact approved Fate template .blend')
   before={a.as_pointer() for a in bpy.data.armatures}
   with bpy.data.libraries.load(str(p),link=False) as (src,dst):dst.armatures=src.armatures
   imported=[a for a in bpy.data.armatures if a.as_pointer() not in before]
   usable=[a for a in imported if 'Fate_Head' in a.bones]
   if len(usable)!=1:raise ValueError('Expected exactly one armature with Fate_Head in template')
   m=usable[0].bones['Fate_Head'].matrix_local.copy()
   if not similarity(m):raise ValueError('Template Fate_Head local matrix is not a positive similarity')
   frame.matrix_world=m;frame['fate_frame_verified']=True;frame['fate_template_name']=p.name
   frame['fate_template_armature']=usable[0].name
   frame['fate_template_sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
   frame['fate_template_head_rest_matrix']=json.dumps(mat_rows(m))
   self.report({'INFO'},'Loaded template bone frame. Artwork scene coordinates must be template armature-local meters.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
  finally:
   for a in imported:
    if a.users==0:bpy.data.armatures.remove(a)
class FATE_OT_retopo_draft(_Base,Operator):
 bl_idname='fate_art.retopo_draft';bl_label='Create shrinkwrap retopo starter quad';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   sculpt=ctx.active_object
   if sculpt is None or sculpt.type!='MESH' or sculpt.get(MARKER):raise ValueError('Select original artist sculpt mesh')
   if sculpt.mode!='OBJECT':raise ValueError('Switch sculpt to Object Mode')
   root=collection(STUDIO,ctx.scene.collection);drafts=collection('FATE_ART_RETOPO_DRAFTS',root)
   pts=[sculpt.matrix_world@Vector(p) for p in sculpt.bound_box]
   lo=Vector([min(p[k] for p in pts) for k in range(3)]);hi=Vector([max(p[k] for p in pts) for k in range(3)])
   center=(lo+hi)/2;extent=max((hi-lo).length,.05)*.035
   # One manually editable front starter quad, not an inferred anatomy.
   coords=[(center.x+dx,lo.y-.003,center.z+dz) for dx,dz in [(-extent,-extent),(extent,-extent),(extent,extent),(-extent,extent)]]
   mesh=bpy.data.meshes.new(sculpt.name+'_retopo_cage');mesh.from_pydata(coords,[],[(0,1,2,3)]);mesh.update()
   o=bpy.data.objects.new(sculpt.name+'_RetopoDraft',mesh);drafts.objects.link(o)
   mat=bpy.data.materials.new(o.name+'_neutral');mat.diffuse_color=(.65,.65,.65,1);mesh.materials.append(mat)
   o['fate_retopo_draft']=True;o['fate_retopo_target']=sculpt.name;o.show_in_front=True;o.display_type='WIRE'
   sw=o.modifiers.new('Editable shrinkwrap to artist sculpt','SHRINKWRAP');sw.target=sculpt;sw.wrap_method='NEAREST_SURFACEPOINT';sw.offset=.0005
   bpy.ops.object.select_all(action='DESELECT');o.select_set(True);ctx.view_layer.objects.active=o
   self.report({'INFO'},'Editable one-quad starter; extend with native Poly Build and face snapping. Draft cannot be exported while modifier active.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_retopo_snapshot(_Base,Operator):
 bl_idname='fate_art.retopo_snapshot';bl_label='Snapshot evaluated retopo as clean editable source';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   draft=ctx.active_object
   if draft is None or draft.type!='MESH' or not draft.get('fate_retopo_draft'):raise ValueError('Select a retopo draft')
   if draft.mode!='OBJECT' or draft.parent or draft.constraints or draft.vertex_groups or draft.data.shape_keys:raise ValueError('Resolve draft parenting/constraints/weights/shape keys and use Object Mode')
   if len(draft.modifiers)!=1 or draft.modifiers[0].type!='SHRINKWRAP' or not draft.modifiers[0].target:raise ValueError('Expected a single live authoring shrinkwrap target')
   dep=ctx.evaluated_depsgraph_get();ev=draft.evaluated_get(dep);mesh=bpy.data.meshes.new_from_object(ev,preserve_all_data_layers=True,depsgraph=dep)
   if not mesh.polygons:
    bpy.data.meshes.remove(mesh);raise ValueError('Retopo draft has no faces')
   root=collection(STUDIO,ctx.scene.collection);col=collection('FATE_ART_STAGED_SOURCES',root)
   o=bpy.data.objects.new(draft.name+'_CleanSource',mesh);col.objects.link(o);o.matrix_world=draft.matrix_world.copy()
   o['fate_retopo_source_draft']=draft.name;o['fate_art_staged']=False
   bpy.ops.object.select_all(action='DESELECT');o.select_set(True);ctx.view_layer.objects.active=o
   self.report({'INFO'},'Independent evaluated geometry copy created; original draft and sculpt unchanged. Tag deliberately after review.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_tag(_Base,Operator):
 bl_idname='fate_art.tag_mesh';bl_label='Assign active source mesh role';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   st=ctx.scene.fate_art_studio;o=ctx.active_object
   if o is None or o.type!='MESH' or o.get(MARKER):raise ValueError('Select one artist-owned mesh')
   n=st.node_name.strip()
   if not n.startswith('Fate_') or len(n)>63:raise ValueError('Export node must be exact Fate_ name (<=63 chars)')
   o['fate_art_material_role']=st.role;o['fate_art_export_node']=n;o['fate_art_replace_existing']=bool(st.replace_existing)
   o['fate_art_staged']=True
   self.report({'INFO'},'Tagged source without changing topology, transform or object name')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_untag(_Base,Operator):
 bl_idname='fate_art.untag_mesh';bl_label='Remove active source from export stage';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  o=ctx.active_object
  if o is None or o.type!='MESH':return self.fail('Select a mesh')
  o['fate_art_staged']=False;return {'FINISHED'}
class FATE_OT_bind_expression(_Base,Operator):
 bl_idname='fate_art.bind_expression';bl_label='Bind explicit active source expression';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   st=ctx.scene.fate_art_studio;o=ctx.active_object;k=st.expression_target.strip();channel=st.expression_channel
   if o is None or o.type!='MESH' or not o.get('fate_art_staged') or not o.data.shape_keys:raise ValueError('Tag mesh and select its authored shape keys first')
   if k not in o.data.shape_keys.key_blocks or k==o.data.shape_keys.key_blocks[0].name:raise ValueError('Exact non-Basis shape key name required')
   if k.startswith(STATIC_PREFIXES):raise ValueError('Static identity/draft keys cannot become dynamic expressions')
   if k.startswith('FATE_EXP_') and k!=EXPRESSION_CHANNELS[channel]:raise ValueError('Reserved expression key mapped to wrong channel')
   bindings=json.loads(o.get('fate_art_expression_bindings','{}'))
   if any(target==k and group!=channel for group,target in bindings.items()):raise ValueError('One authored key cannot bind two expression channels')
   bindings[channel]=k;o['fate_art_expression_bindings']=json.dumps(bindings)
   self.report({'INFO'},'Explicit authored key binding saved; no inference or shape-key rename')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_clear_expression(_Base,Operator):
 bl_idname='fate_art.clear_expression';bl_label='Clear selected channel on active source';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   o=ctx.active_object
   if o is None or o.type!='MESH':raise ValueError('Select source mesh')
   b=json.loads(o.get('fate_art_expression_bindings','{}'));b.pop(ctx.scene.fate_art_studio.expression_channel,None)
   o['fate_art_expression_bindings']=json.dumps(b);return {'FINISHED'}
  except Exception as e:return self.fail(e)
def stage_expressions(objects):
 out={}
 for o in objects:
  keys=list(o.data.shape_keys.key_blocks)[1:] if o.data.shape_keys else []
  dynamic={k.name for k in keys if not k.name.startswith(STATIC_PREFIXES)}
  b=json.loads(o.get('fate_art_expression_bindings','{}'))
  if not isinstance(b,dict) or not set(b)<=set(EXPRESSION_CHANNELS) or len(set(b.values()))!=len(b):raise ValueError('Invalid/duplicate expression bindings: '+o.name)
  if set(b.values())!=dynamic:raise ValueError('Explicitly bind all non-static authored shape keys to blink/smile: '+o.name)
  for group,k in b.items():
   if k.startswith('FATE_EXP_') and k!=EXPRESSION_CHANNELS[group]:raise ValueError('Reserved expression channel mismatch: '+o.name)
   out.setdefault(group,[]).append({'node':o['fate_art_export_node'],'authored_target':k})
 return out
def stage_records(scene):
 bpy.context.view_layer.update()
 frame=owned(FRAME)
 if frame is None or not frame.get('fate_frame_verified'):raise ValueError('Load actual Fate_Head template frame before staging')
 # Detect manual frame edits after loading; do not silently move the bone.
 exact=Matrix(json.loads(frame['fate_template_head_rest_matrix']))
 if any(abs(frame.matrix_world[i][j]-exact[i][j])>2e-5 for i in range(4) for j in range(4)):
  raise ValueError('Fate_Head rest frame was manually changed; reload approved template')
 inv=exact.inverted();objects=[];records=[];seen=set();roles={r[0] for r in ROLE_ITEMS}
 for o in sorted(scene.objects,key=lambda a:a.name):
  if not o.get('fate_art_staged'):continue
  if o.type!='MESH' or o.get(MARKER):raise ValueError('Non-artist mesh in export stage: '+o.name)
  if o.parent or o.modifiers or o.constraints or o.vertex_groups or o.animation_data:raise ValueError('Unresolved parent/modifier/constraint/weights/animation: '+o.name)
  if len(o.data.materials)!=1 or o.data.materials[0] is None:raise ValueError('Exactly one geometry-role source material required: '+o.name)
  m=o.data.materials[0]
  # Binder assigns canonical template material. No images/linked graphs
  # are included in geometry staging; artist pigment pipeline is separate.
  if m.use_nodes and any(n.type in ('TEX_IMAGE','GROUP','TEX_ENVIRONMENT') for n in m.node_tree.nodes):
   raise ValueError('Texture/group material on geometry-only staged source; create a deliberate neutral-role copy: '+o.name)
  if m.library or o.library or o.data.library:raise ValueError('Make artist geometry local before stage: '+o.name)
  if o.data.shape_keys and (not o.data.shape_keys.use_relative or o.data.shape_keys.animation_data):
   raise ValueError('Only neutral independent Basis-relative shape keys supported: '+o.name)
  if o.data.shape_keys and any(abs(k.value)>1e-6 for k in list(o.data.shape_keys.key_blocks)[1:]):
   raise ValueError('Neutral shape key values must be zero: '+o.name)
  if o.data.shape_keys and any(k.relative_key!=o.data.shape_keys.key_blocks[0] for k in list(o.data.shape_keys.key_blocks)[1:]):
   raise ValueError('Chained shape keys are unsupported: '+o.name)
  if not o.data.vertices or not o.data.polygons:raise ValueError('Empty source mesh: '+o.name)
  x=inv@o.matrix_world
  if not similarity(x):raise ValueError('Source-to-head transform must be positive uniform similarity: '+o.name)
  node=o.get('fate_art_export_node','');role=o.get('fate_art_material_role','')
  if not node.startswith('Fate_') or node in seen or role not in roles:raise ValueError('Invalid/duplicate export role or stable node: '+o.name)
  seen.add(node);objects.append(o)
  records.append({'source_object':o.name,'export_node':node,'replace_existing':bool(o.get('fate_art_replace_existing')),'material_role':role,'source_to_head_rest':mat_rows(x)})
 if not objects:raise ValueError('Tag at least one artist source mesh')
 stage_expressions(objects)
 return objects,records
class FATE_OT_export(_Base,Operator):
 bl_idname='fate_art.export_geometry';bl_label='Export clean artist source + explicit Fate mapping'
 def execute(self,ctx):
  try:
   st=ctx.scene.fate_art_studio;objects,records=stage_records(ctx.scene)
   if not st.destination.strip():raise ValueError('Choose a new output directory')
   p=Path(bpy.path.abspath(st.destination)).expanduser();p.mkdir(parents=True,exist_ok=True)
   files=[p/'source.blend',p/'mapping.json',p/'studio-receipt.json']
   if any(f.exists() for f in files):raise ValueError('Output files already exist; choose a fresh directory')
   # Write only source objects and their mesh dependencies, not cameras,
   # reference scene objects/images, artist scratch, or the template.
   bpy.data.libraries.write(str(files[0]),set(objects),fake_user=True,compress=True)
   mapping={'version':1,'meshes':records}
   expressions=stage_expressions(objects)
   if expressions:mapping['expressions']=expressions
   files[1].write_text(json.dumps(mapping,indent=2)+'\n')
   files[2].write_text(json.dumps({'geometry_only':True,'production_approved':False,'runtime_bound':False,'target_template':owned(FRAME)['fate_template_name'],'target_template_sha256':owned(FRAME).get('fate_template_sha256',''),'mesh_sources':[o.name for o in objects],'private_reference_in_export':False,'coordinate_contract':'artist world = template armature local meters; source mesh local -> actual Fate_Head rest local'},indent=2)+'\n')
   self.report({'INFO'},'Saved source.blend and explicit mapping.json; separate binder/QA required')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_review(_Base,Operator):
 bl_idname='fate_art.render_neutral';bl_label='Render actual calibrated neutral clay triptych'
 def execute(self,ctx):
  sc=ctx.scene;st=sc.fate_art_studio;s=sc.display.shading
  save=(sc.render.engine,sc.camera,sc.render.filepath,sc.render.resolution_x,sc.render.resolution_y,sc.render.resolution_percentage,s.light,s.color_type,s.show_cavity,s.show_shadows,tuple(s.single_color),s.studio_light)
  try:
   if not st.destination.strip():raise ValueError('Choose a new output directory')
   p=Path(bpy.path.abspath(st.destination)).expanduser();p.mkdir(parents=True,exist_ok=True)
   expected=[p/('neutral-'+k+'.png') for k,_,_ in VIEW_ITEMS]
   if any(q.exists() for q in expected):raise ValueError('Neutral review files already exist; choose fresh directory')
   studio(st,sc,False);sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=sc.render.resolution_y=720;sc.render.resolution_percentage=100
   s.light='STUDIO';s.color_type='SINGLE';s.single_color=(.64,.62,.60);s.show_cavity=True;s.show_shadows=True
   for k,_,_ in VIEW_ITEMS:
    sc.camera=owned(camera_name(k));sc.render.filepath=str(p/('neutral-'+k+'.png'));bpy.ops.render.render(write_still=True)
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
  finally:
   eng,cam,path,x,y,percent,light,ctype,cavity,shadow,col,sl=save
   sc.render.engine=eng;sc.camera=cam;sc.render.filepath=path;sc.render.resolution_x=x;sc.render.resolution_y=y;sc.render.resolution_percentage=percent
   s.light=light;s.color_type=ctype;s.show_cavity=cavity;s.show_shadows=shadow;s.single_color=col
   try:s.studio_light=sl
   except:pass
class FATE_PT_art(Panel):
 bl_label='Fate Technical Art Studio';bl_idname='FATE_PT_art';bl_space_type='VIEW_3D';bl_region_type='UI';bl_category='Fate Art'
 def draw(self,ctx):
  l=self.layout;st=ctx.scene.fate_art_studio
  b=l.box();b.label(text='1. Calibrate neutral orthographic views')
  b.prop(st,'center');b.prop(st,'head_height');b.prop(st,'frame_scale');b.operator('fate_art.setup');b.operator('fate_art.calibrate')
  r=b.row(align=True)
  for k,title,_ in VIEW_ITEMS:r.operator('fate_art.view',text=title).view=k
  b=l.box();b.label(text='2. Private local guide (not export)')
  b.prop(st,'active_view');b.prop(st,'reference_path');b.prop(st,'reference_scale');b.prop(st,'reference_offset');b.prop(st,'reference_opacity');b.operator('fate_art.reference')
  b=l.box();b.label(text='3. Artist-owned topology and source role')
  b.label(text='Sculpt / retopo any original editable mesh.')
  b.operator('fate_art.retopo_draft');b.operator('fate_art.retopo_snapshot')
  b.prop(st,'role');b.prop(st,'node_name');b.prop(st,'replace_existing');b.operator('fate_art.tag_mesh');b.operator('fate_art.untag_mesh')
  b.prop(st,'expression_channel');b.prop(st,'expression_target');b.operator('fate_art.bind_expression');b.operator('fate_art.clear_expression')
  b=l.box();b.label(text='4. Real Fate_Head rest-frame mapping')
  b.prop(st,'template_path');b.operator('fate_art.load_head_frame')
  b.label(text='World = template armature-local meters.')
  b=l.box();b.label(text='5. Neutral visual review & geometry handoff')
  b.prop(st,'destination');b.operator('fate_art.render_neutral');b.operator('fate_art.export_geometry')
  b.label(text='No production approval implied.')
classes=(FATE_ArtSettings,FATE_OT_setup,FATE_OT_calibrate,FATE_OT_view,FATE_OT_reference,FATE_OT_load_frame,FATE_OT_retopo_draft,FATE_OT_retopo_snapshot,FATE_OT_tag,FATE_OT_untag,FATE_OT_bind_expression,FATE_OT_clear_expression,FATE_OT_export,FATE_OT_review,FATE_PT_art)
def register():
 for c in classes:bpy.utils.register_class(c)
 bpy.types.Scene.fate_art_studio=PointerProperty(type=FATE_ArtSettings)
def unregister():
 del bpy.types.Scene.fate_art_studio
 for c in reversed(classes):bpy.utils.unregister_class(c)
if __name__=='__main__':register()
