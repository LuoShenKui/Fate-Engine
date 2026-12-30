import bpy,sys,json,addon_utils,importlib
from pathlib import Path
out=Path(sys.argv[sys.argv.index('--')+1]);sc=bpy.context.scene
module='bl_ext.fate_local.fate_authoring';assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);assert sc.get('fate_sample_mock_only')
assert not (out/'maps').exists()
images=[i for i in bpy.data.images if i.packed_file];assert len(images)==3 and all(i.filepath.startswith('//maps/') for i in images)
assert not any(o.name.startswith('FATE_ART_REF_') for o in sc.objects)
assert len(sc.fate_pigment_entries)==3
for e in sc.fate_pigment_entries:
 assert ext.pigment.digest_pixels(ext.pigment.rgba(e.image))==e.reviewed_sha
assert bpy.ops.fate_authoring.refresh_readiness()=={'FINISHED'}
q=json.loads(sc[ext.readiness.KEY]);assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['pigment']['state']=='DRAFT_PREFLIGHT_PASS' and q['geometry']['source_count']==2 and q['pigment']['reviewed_count']==3
assert not q['product_acceptance'] and q['runtime_material_signing']=='NOT_VERIFIED_OR_PERFORMED_BY_TOOL'
(out/'reopened-readiness.json').write_text(json.dumps(q,indent=2)+'\n')
# Actual neutral review from the cold-reopened mock scene, no saved changes to sample.
sc.fate_art_studio.destination=str(out/'neutral-review')
assert bpy.ops.fate_art.render_neutral()=={'FINISHED'}
for k in ['front','quarter','profile']:assert (out/'neutral-review'/('neutral-'+k+'.png')).is_file()
receipt={'cold_reopen_without_map_directory':True,'actual_installed_extension':True,'persisted_role_sources':2,'persisted_reviewed_packed_maps':3,'current_map_digests_equal':True,'refreshed_geometry':'SOURCE_PREFLIGHT_PASS','refreshed_pigment':'DRAFT_PREFLIGHT_PASS','actual_neutral_review_views':3,'private_references':0,'runtime_material_signing':False,'production_art':False}
(out/'reopen-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
