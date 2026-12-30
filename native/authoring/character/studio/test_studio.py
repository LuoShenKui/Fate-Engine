import bpy,sys,importlib.util,json,math,hashlib
from pathlib import Path
from mathutils import Matrix,Vector
root=Path(__file__).resolve().parent
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
if len(args)!=2:raise ValueError('Usage: blender -b -t 2 --python test_studio.py -- TEMPLATE.blend FRESH_OUTPUT_DIR')
template=str(Path(args[0]).resolve());out=Path(args[1]).resolve();out.mkdir(parents=True,exist_ok=False)
spec=importlib.util.spec_from_file_location('fate_technical_art_studio',root/'fate_technical_art_studio.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);m.register()
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False);sc=bpy.context.scene;st=sc.fate_art_studio
st.center=(0,0,1.52);st.head_height=.22;st.frame_scale=1.45
assert bpy.ops.fate_art.setup()=={'FINISHED'}
# Cameras same exact scale and target, relative viewing axes.
cams={k:bpy.data.objects[m.camera_name(k)] for k,_,_ in m.VIEW_ITEMS}
for k,o in cams.items():assert o.data.type=='ORTHO' and abs(o.data.ortho_scale-.319)<1e-6
assert len([o for o in sc.objects if o.get('fate_landmark')])==len(m.LANDMARKS)
# Editable landmarks preserved across update/calibrate.
crown=bpy.data.objects['FATE_LM_Crown'];old=crown.location.copy();crown.location.z+=.01
assert bpy.ops.fate_art.calibrate()=={'FINISHED'}
assert abs(st.head_height-.23)<1e-6
assert (crown.location-old).length>.009
crown.location=old;assert bpy.ops.fate_art.calibrate()=={'FINISHED'}
# Load actual B04 template bone frame. Do not modify template.
st.template_path=template;assert bpy.ops.fate_art.load_head_frame()=={'FINISHED'}
frame=bpy.data.objects[m.FRAME];print('FRAME',frame.matrix_world)
frame_before=frame.matrix_world.copy()
# Portable artifact BEFORE private guide or mock; explicit cameras and marks.
st.template_path=''
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-technical-art-studio-template.blend'),compress=True)
# Generated dummy local guide (not an actual private reference): proof the
# guide can be loaded but is excluded from clean geometry library.
im=bpy.data.images.new('PRIVATE_GUIDE_TEST_MARKER',32,32);im.pixels[:]=[.1,.4,.8,1]*1024;im.filepath_raw=str(out/'PRIVATE_GUIDE_TEST_MARKER.png');im.file_format='PNG';im.save();bpy.data.images.remove(im)
st.reference_path=str(out/'PRIVATE_GUIDE_TEST_MARKER.png');st.reference_scale=.8;st.reference_opacity=.4
assert bpy.ops.fate_art.reference()=={'FINISHED'}
guide=bpy.data.objects['FATE_ART_REF_FRONT'];assert guide.hide_render and guide.data.name.startswith('PRIVATE_GUIDE_TEST_MARKER')
assert bpy.ops.fate_art.view(view='profile')=={'FINISHED'};assert guide.hide_get()
assert bpy.ops.fate_art.view(view='front')=={'FINISHED'};assert not guide.hide_get()
# Rigid mock only, explicitly not art. Mesh-local coordinates in meters.
def mock(name,role,node,center,scale,keys=False):
 bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=8,radius=1)
 o=bpy.context.object;o.name=name
 for v in o.data.vertices:
  v.co.x*=scale[0];v.co.y*=scale[1];v.co.z*=scale[2]
 # Source mesh local -> verified head rest, artist scene = rig-local meters.
 o.matrix_world=frame.matrix_world@Matrix.Translation(Vector(center))
 mat=bpy.data.materials.new(name+' neutral role');mat.diffuse_color=(.6,.6,.6,1);o.data.materials.append(mat)
 if keys:
  o.shape_key_add(name='Basis');q=o.shape_key_add(name='Original_Blink')
  q.data[3].co.x+=.002;q.value=0
 st.role=role;st.node_name=node;st.replace_existing=False
 assert bpy.ops.fate_art.tag_mesh()=={'FINISHED'}
 return o
# Fate Head +Y is vertical, source mock shapes intentionally simple.
head=mock('MockArtistHead','HeadSkin','Fate_StudioMockHead',(0,.08,0),(.066,.090,.065),True)
eye=mock('MockArtistEye','EyeSurface','Fate_StudioMockEye',(.025,.075,.047),(.014,.015,.014))
# No implicit authored key discovery: explicit human binding required.
try:m.stage_records(sc);raise AssertionError('unbound dynamic key should reject')
except ValueError as e:assert 'Explicitly bind' in str(e)
bpy.context.view_layer.objects.active=head
st.expression_channel='blink';st.expression_target='Original_Blink'
assert bpy.ops.fate_art.bind_expression()=={'FINISHED'}
# Actual non-destructive retopo starter and evaluated snapshot on artist mock.
bpy.context.view_layer.objects.active=head
bpy.ops.object.select_all(action='DESELECT');head.select_set(True)
base_bytes=tuple(tuple(v.co) for v in head.data.vertices)
assert bpy.ops.fate_art.retopo_draft()=={'FINISHED'}
draft=bpy.context.active_object
assert draft.get('fate_retopo_draft') and len(draft.data.vertices)==4 and draft.modifiers[0].target==head
assert bpy.ops.fate_art.retopo_snapshot()=={'FINISHED'}
snapshot=bpy.context.active_object
assert len(snapshot.data.vertices)==4 and not snapshot.modifiers and len(draft.modifiers)==1
assert tuple(tuple(v.co) for v in head.data.vertices)==base_bytes
# Delete only the synthetic test draft and snapshot prior to two-mesh proof.
bpy.data.objects.remove(snapshot,do_unlink=True);bpy.data.objects.remove(draft,do_unlink=True)
# Ensure negative validation before actual export.
head.data.shape_keys.key_blocks['Original_Blink'].value=.4
try:m.stage_records(sc);raise AssertionError('nonzero key should reject')
except ValueError as e:assert 'Neutral shape key' in str(e)
head.data.shape_keys.key_blocks['Original_Blink'].value=0

q=head.modifiers.new('Unresolved forbidden modifier','SUBSURF')
try:m.stage_records(sc);raise AssertionError('modifier should reject')
except ValueError as e:assert 'Unresolved' in str(e)
head.modifiers.remove(q)
old_node=eye['fate_art_export_node'];eye['fate_art_export_node']=head['fate_art_export_node']
try:m.stage_records(sc);raise AssertionError('duplicate should reject')
except ValueError as e:assert 'duplicate' in str(e)
eye['fate_art_export_node']=old_node
frame.location.x+=.01
try:m.stage_records(sc);raise AssertionError('edited frame should reject')
except ValueError as e:assert 'manually changed' in str(e)
frame.matrix_world=frame_before
# Dependency graph update ensures values are synchronized.
bpy.context.view_layer.update()
objects,recs=m.stage_records(sc);assert {r['source_object'] for r in recs}=={'MockArtistHead','MockArtistEye'}
st.destination=str(out/'export')
assert bpy.ops.fate_art.export_geometry()=={'FINISHED'}
mapping=json.loads((out/'export/mapping.json').read_text())
assert mapping['expressions']=={'blink':[{'node':'Fate_StudioMockHead','authored_target':'Original_Blink'}]}
for r in mapping['meshes']:
 o=bpy.data.objects[r['source_object']];expected=frame_before.inverted()@o.matrix_world
 assert max(abs(r['source_to_head_rest'][i][j]-expected[i][j]) for i in range(4) for j in range(4))<1e-6
# Inspect clean staged .blend without importing artwork. Reference image,
# cameras and guide object should be absent; named source meshes exist.
with bpy.data.libraries.load(str(out/'export/source.blend'),link=False) as (src,dst):
 assert set(src.objects)=={'MockArtistHead','MockArtistEye'},src.objects
 assert not src.images,src.images
 assert not src.cameras,src.cameras
 assert not src.armatures,src.armatures
 dst.objects=src.objects
 imported=dst.objects
assert len(imported)==2
loaded=next(x for x in imported if x.name.startswith('MockArtistHead'))
assert loaded.data.shape_keys and 'Original_Blink' in loaded.data.shape_keys.key_blocks
assert abs(loaded.data.shape_keys.key_blocks['Original_Blink'].data[3].co.x-loaded.data.shape_keys.key_blocks['Basis'].data[3].co.x-.002)<1e-6
for x in imported:bpy.data.objects.remove(x,do_unlink=True)
# Actual neutral calibrated review state restoration.
st.destination=str(out/'review')
save=(sc.render.engine,sc.camera,sc.render.filepath,sc.render.resolution_x)
assert bpy.ops.fate_art.render_neutral()=={'FINISHED'}
assert (sc.render.engine,sc.camera,sc.render.filepath,sc.render.resolution_x)==save
for k,_,_ in m.VIEW_ITEMS:assert (out/'review'/('neutral-'+k+'.png')).is_file()
# Save actual authored test scene without local guide dependency, for users
# to inspect cameras/landmarks. Mock geometry is clearly named.
bpy.data.objects.remove(guide,do_unlink=True)
for image in list(bpy.data.images):
 if image.name.startswith('PRIVATE_GUIDE_TEST_MARKER') and image.users==0:bpy.data.images.remove(image)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-technical-art-studio-mock.blend'),compress=True)
receipt={'mock_only':True,'artist_approval':False,'runtime_acceptance':False,'template':Path(template).name,'camera_views':3,'landmarks':len(m.LANDMARKS),'tests':['setup fixed orthographic cameras and editable landmarks','crown/menton recalibration preserves artist landmark edits','actual template Fate_Head matrix loaded','local reference visible in view and hidden in renders','non-destructive live shrinkwrap retopo draft and explicit evaluated source snapshot','modifier/duplicate/edited-frame/nonzero-key/unbound-dynamic-key negative controls','explicit authored blink key binding emitted for actual binder','clean source library contains only two role-tagged meshes, no images/cameras/armature','independent shape target survives staged source reload','source-to-head-rest row-major matrix matches actual world composition','three actual neutral renders and restored scene state']}
(out/'test-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
