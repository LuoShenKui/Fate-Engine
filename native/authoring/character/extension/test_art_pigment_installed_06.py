"""Use the ACTUALLY installed extension in isolated BLENDER_USER_* environment."""
import bpy, sys, json, importlib, addon_utils, hashlib
from pathlib import Path
import numpy as np
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
if len(args)!=2:raise ValueError('Usage: blender -b --python test_installed_extension.py -- TEMPLATE.blend FRESH_OUTPUT')
template=Path(args[0]).resolve();out=Path(args[1]).resolve();out.mkdir(parents=True,exist_ok=False)
module='bl_ext.fate_local.fate_authoring'
assert addon_utils.check(module)==(True,True),addon_utils.check(module)
ext=importlib.import_module(module)
s=ext.studio;p=ext.pigment;r=ext.readiness
def registered():
 return all(hasattr(bpy.types.Scene,k) for k in ('fate_art_studio','fate_pigment','fate_pigment_entries','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark')) and all(hasattr(bpy.types,k) for k in ('FATE_PT_art','FATE_PT_pigment','FATE_PT_readiness_art','FATE_PT_readiness_pigment'))
assert registered()
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
sc=bpy.context.scene;sc.name='Fate Authoring Sample - MOCK ONLY';sc['fate_sample_mock_only']=True
def snap():
 assert bpy.ops.fate_authoring.refresh_readiness()=={'FINISHED'}
 q=json.loads(sc[r.KEY]);assert q['artist_acceptance']=='NOT_ASSESSED_BY_TOOL' and q['runtime_material_signing']=='NOT_VERIFIED_OR_PERFORMED_BY_TOOL' and q['runtime_asset_binding']=='NOT_VERIFIED_OR_PERFORMED_BY_TOOL' and not q['product_acceptance']
 return q
initial=snap();assert initial['geometry']['state']=='NOT_STAGED' and initial['pigment']['state']=='NOT_REGISTERED'
ast=sc.fate_art_studio;st=sc.fate_pigment;ast.center=(0,0,1.52);ast.head_height=.22;ast.frame_scale=1.65
ast.template_path=str(template);assert bpy.ops.fate_art.setup()=={'FINISHED'};assert bpy.ops.fate_art.load_head_frame()=={'FINISHED'}
ast.template_path='' # portable sample no local template path
def activate(o):
 bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
def source(name,node,role,x,radius):
 bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=8,radius=radius,location=(x,0,1.52))
 o=bpy.context.object;o.name=name;mat=bpy.data.materials.new(name+' neutral');mat.diffuse_color=(.6,.6,.6,1);o.data.materials.append(mat)
 ast.role=role;ast.node_name=node;ast.replace_existing=False;assert bpy.ops.fate_art.tag_mesh()=={'FINISHED'}
 return o
head=source('MOCK_source_skin_sphere','Fate_MockAuthoringSkin','HeadSkin',-.07,.045)
hair=source('MOCK_source_hair_sphere','Fate_MockAuthoringHair','HairBase',.07,.045)
activate(head);head.shape_key_add(name='Basis');k=head.shape_key_add(name='Mock_AuthoredBlink');k.data[3].co.x+=.001;k.value=0
ast.expression_channel='blink';ast.expression_target='Mock_AuthoredBlink';assert bpy.ops.fate_art.bind_expression()=={'FINISHED'}
q=snap();assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['geometry']['expressions']=={'blink':1};assert q['pigment']['state']=='NOT_REGISTERED'
# Explicit registered sample paint on two non-character synthetic spheres.
def map_entry(obj,sem,a):
 activate(obj);st.semantic=sem;st.uv_layer='UVMap';st.artist='Synthetic Sample';st.origin_note='Original synthetic sample geometry map';st.attested=True;st.size='128'
 assert bpy.ops.fate_pigment.create_canvas()=={'FINISHED'}
 e=sc.fate_pigment_entries[st.entry_index]
 e.image.pixels.foreach_set(np.ascontiguousarray(a[::-1]).astype(np.float32).ravel()/255.);e.image.update()
 assert np.array_equal(p.rgba(e.image),a)
 st.review_note='Current synthetic sample pixels and UV reviewed';st.review_confirm=True;assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
 return e
u,v=np.meshgrid(np.arange(128),np.arange(128))
base=np.zeros((128,128,4),np.uint8);base[:,:,:3]=np.stack([90+u,70+v,np.where((u//16+v//16)%2,150,60)],axis=2);base[:,:,3]=255
e0=map_entry(head,'base_color',base)
mask=np.zeros((128,128,4),np.uint8);mask[:,:,3]=255;mask[:,:,:3]=(u+v)[:,:,None]//2
e1=map_entry(head,'face_threshold_draft',mask)
band=np.zeros((128,128,4),np.uint8);band[:,:,3]=255;band[:,:,:3]=np.uint8(np.clip(1-abs(v-(45+14*np.sin(u/20)))/8,0,1)*255)[:,:,None]
e2=map_entry(hair,'hair_band_draft',band)
q=snap();assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['pigment']['state']=='DRAFT_PREFLIGHT_PASS' and q['pigment']['reviewed_count']==3
assert q['camera_studio']['orthographic_count']==3 and q['camera_studio']['same_scale'] and q['camera_studio']['landmarks']==21 and q['camera_studio']['frame_matches_recorded']
# Manual readiness distinguishes blocked geometry and stale map, no aggregate approval.
head.data.shape_keys.key_blocks['Mock_AuthoredBlink'].value=.4
q=snap();assert q['geometry']['state']=='BLOCKED' and q['pigment']['state']=='DRAFT_PREFLIGHT_PASS'
head.data.shape_keys.key_blocks['Mock_AuthoredBlink'].value=0
pixels=e0.image.pixels[:];e0.image.pixels[0]=0.0;e0.image.update()
q=snap();assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['pigment']['state']=='BLOCKED' and q['pigment']['reviewed_count']==2
e0.image.pixels[:]=pixels;e0.image.update()
q=snap();assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['pigment']['state']=='DRAFT_PREFLIGHT_PASS'
# Actual local artist draft export; portable sample copies only clean reviewed
# synthetic map pixels into its scene. The add-on never auto-packs guides.
st.destination=str(out/'sample-drafts');assert bpy.ops.fate_pigment.export_bundle()=={'FINISHED'}
manifest=json.loads((out/'sample-drafts/pigment-manifest.json').read_text());records={(m['export_node'],m['map_semantic']):m for m in manifest['maps']}
for e in sc.fate_pigment_entries:
 row=records[(e.node,e.semantic)]
 old=e.image;im=bpy.data.images.load(str(out/'sample-drafts'/row['path']),check_existing=False);im.colorspace_settings.name=p.colors(e.semantic)
 assert p.digest_pixels(p.rgba(im))==e.reviewed_sha;im.pack();im.filepath='//'+row['path'];e.image=im
 if old.users==0:bpy.data.images.remove(old)
st.destination='' # no local output path in portable sample
assert len([im for im in bpy.data.images if im.packed_file])==3
# Actual Texture Paint preview of the clean packed authored base, independent
# source retains simple material. Keep sample previews separated below sources.
st.entry_index=0;assert bpy.ops.fate_pigment.preview()=={'FINISHED'}
preview=bpy.context.active_object;preview.location.z-=.11;preview.name='MOCK_paint_preview_not_geometry_stage'
assert preview.get('fate_art_staged')==False
q=snap();assert q['geometry']['source_count']==2 and q['pigment']['reviewed_count']==3
# Repeated explicit disable / enable via Blender preferences operators.
before=[(e.node,e.semantic,e.reviewed_sha,e.image.name) for e in sc.fate_pigment_entries]
assert bpy.ops.preferences.addon_disable(module=module)=={'FINISHED'}
assert not registered()
assert not hasattr(bpy.types.Scene,'fate_art_studio') and not hasattr(bpy.types,'FATE_PT_readiness_art')
assert addon_utils.check(module)==(False,False)
# Underlying artist-owned objects and private metadata are not deleted.
assert bpy.data.objects.get('MOCK_source_skin_sphere') is not None
# Simulate an independently registered standalone Studio. Combined wrapper
# must refuse coexistence without unregistering or overwriting standalone state.
ext.studio.register()
try:
 result=bpy.ops.preferences.addon_enable(module=module)
 assert result=={'CANCELLED'},result
except RuntimeError as exc:assert 'standalone' in str(exc).lower()
assert hasattr(bpy.types.Scene,'fate_art_studio') and not hasattr(bpy.types.Scene,'fate_pigment')
ext.studio.unregister()
assert bpy.ops.preferences.addon_enable(module=module)=={'FINISHED'}
assert addon_utils.check(module)==(True,True) and registered()
assert [(e.node,e.semantic,e.reviewed_sha,e.image.name) for e in sc.fate_pigment_entries]==before
q=snap();assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['pigment']['state']=='DRAFT_PREFLIGHT_PASS'
# Second disable/enable ensures class IDs do not leak.
assert bpy.ops.preferences.addon_disable(module=module)=={'FINISHED'}
assert not registered()
assert bpy.ops.preferences.addon_enable(module=module)=={'FINISHED'}
assert registered();q=snap();assert q['geometry']['source_count']==2 and q['pigment']['reviewed_count']==3
# Leave isolated config extension enabled for independent reopening.
bpy.ops.wm.save_userpref()
for screen in bpy.data.screens:
 for area in screen.areas:
  if area.type=='VIEW_3D':area.spaces.active.show_region_ui=True
# Portable source sample itself contains no private reference image or path.
assert not any(o.name.startswith('FATE_ART_REF_') for o in sc.objects)
assert all(im.filepath.startswith('//maps/') for im in bpy.data.images if im.packed_file)
assert not ast.template_path and not st.destination
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-authoring-portable-sample.blend'),compress=True)
(out/'readiness-snapshot.json').write_text(json.dumps(q,indent=2)+'\n')
receipt={'actual_installed_version':'0.6.0','installed_module':module,'actual_install':True,'enable_disable_reenable_cycles':2,'initial_empty_not_ready':True,'stale_geometry_and_pigment_detected_independently':True,'sample_persisted_entries':3,'source_meshes':2,'reviewed_draft_maps':3,'packed_explicit_synthetic_maps':3,'private_references':0,'portable_sample_sha256':hashlib.sha256((out/'Fate-authoring-portable-sample.blend').read_bytes()).hexdigest(),'production_art':False,'runtime_signing':False,'tests':['installed extension registers both exact modules + readiness panels','cold empty status not staged/not registered','actual template frame and 3 camera/21 landmark studio','2 source roles incl explicit authored blink, exact UV','3 reviewed original synthetic drafts','independent geometry and pigment blocked-state negative controls','paint preview excluded from geometry stage','2 disable/re-enable cycles, source/data registrations survive','standalone coexistence rejected without unregistering it','saved clean portable sample with only explicitly packed synthetic maps']}
(out/'test-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
