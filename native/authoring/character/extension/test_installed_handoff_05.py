"""Installed additive 0.5.0 extension real bind-only proof, synthetic artist source and maps."""
import bpy,sys,json,hashlib,shutil,importlib,addon_utils
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:]
if len(args)!=3:raise ValueError('Usage: blender -b SAMPLE.blend --python test_installed_handoff.py -- REPO TEMPLATE FRESH_OUTPUT')
repo,template,out=map(lambda x:Path(x).resolve(),args);out.mkdir(parents=True,exist_ok=False)
module='bl_ext.fate_local.fate_authoring';assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);h=ext.handoff;sc=bpy.context.scene
assert sc.get('fate_sample_mock_only') and len(sc.fate_pigment_entries)==3
assert bpy.ops.fate_authoring.refresh_readiness()=={'FINISHED'}
q=json.loads(sc[ext.readiness.KEY]);assert q['geometry']['state']=='SOURCE_PREFLIGHT_PASS' and q['pigment']['state']=='DRAFT_PREFLIGHT_PASS'
# Clean actual staged inputs produced by existing studio/pigment operators
# from the same mock source objects and UVs in the portable sample.
sc.fate_art_studio.destination=str(out/'studio-export')
assert bpy.ops.fate_art.export_geometry()=={'FINISHED'}
sc.fate_pigment.destination=str(out/'pigment-export')
assert bpy.ops.fate_pigment.export_bundle()=={'FINISHED'}
st=sc.fate_handoff;st.repo_root=str(repo);st.template_blend=str(template);st.studio_dir=str(out/'studio-export')
st.pigment_manifest=str(out/'pigment-export/pigment-manifest.json');st.output_dir=str(out/'bound-success');st.threads=2
def state():return h.status(sc)
def reject(op,expected):
 try:
  res=op();assert res=={'CANCELLED'},res
 except RuntimeError as exc:
  assert expected.lower() in str(exc).lower(),str(exc)
 q=state();assert expected.lower() in q.get('message','').lower(),q
 return q
# Valid staged input receipt is read-only, exact chosen paths.
assert bpy.ops.fate_handoff.validate()=={'FINISHED'}
valid=state();assert valid['state']=='VALIDATED_INPUTS' and len(valid['staged_receipt']['mapped_nodes'])==2 and len(valid['staged_receipt']['pigment_draft']['maps'])==3
assert not (out/'bound-success').exists()
# Direct no-replace directory publication guard, not just UI preflight.
tmpdir=out/'publish-probe-source';tmpdir.mkdir();(tmpdir/'keep-src').write_text('source')
tmpdest=out/'publish-probe-existing';tmpdest.mkdir()
try:h.publish_no_replace(tmpdir,tmpdest);raise AssertionError('occupied publish should reject')
except (ValueError,OSError):pass
assert (tmpdir/'keep-src').read_text()=='source' and tmpdest.is_dir()
# Occupied output rejected, sentinel unchanged.
occ=out/'occupied';occ.mkdir();(occ/'keep.txt').write_text('owner file')
st.output_dir=str(occ);reject(bpy.ops.fate_handoff.validate,'already exists');assert (occ/'keep.txt').read_text()=='owner file'
st.output_dir=str(out/'bound-success')
# Explicit trust is required even after valid read-only preflight.
assert bpy.ops.fate_handoff.validate()=={'FINISHED'}
st.trust_tools=False;reject(bpy.ops.fate_handoff.bind_geometry,'explicitly trust');assert not (out/'bound-success').exists()
# Revalidation detects changed exact mapping bytes even if semantic JSON same.
assert bpy.ops.fate_handoff.validate()=={'FINISHED'}
mp=out/'studio-export/mapping.json';original=mp.read_bytes();mp.write_bytes(original+b'\n')
st.trust_tools=True;reject(bpy.ops.fate_handoff.bind_geometry,'changed since validation');assert not (out/'bound-success').exists();mp.write_bytes(original)
# Raw reviewed manifest mismatched source or role is rejected.
p=out/'pigment-export/pigment-manifest.json';original_p=p.read_bytes();d=json.loads(original_p);d['maps'][0]['material_role']='HairBase' if d['maps'][0]['material_role']!='HairBase' else 'HeadSkin'
badp=p.parent/'mismatched-review-manifest.json';badp.write_text(json.dumps(d));st.pigment_manifest=str(badp)
reject(bpy.ops.fate_handoff.validate,'does not match');st.pigment_manifest=str(p)
# PNG tamper also rejected after exact byte SHA mismatch.
manifest=json.loads(original_p);mapfile=p.parent/manifest['maps'][0]['path'];raw=mapfile.read_bytes();mapfile.write_bytes(raw+b'x')
reject(bpy.ops.fate_handoff.validate,'map sha');mapfile.write_bytes(raw)
# Existing real binder must reject a structurally plausible but invalid
# replacement target. Panel must NOT create output on tool failure.
badstudio=out/'bad-studio';shutil.copytree(out/'studio-export',badstudio)
badm=json.loads((badstudio/'mapping.json').read_text());badm['meshes'][0]['replace_existing']=True
(badstudio/'mapping.json').write_text(json.dumps(badm))
st.studio_dir=str(badstudio);st.output_dir=str(out/'bound-failed');st.trust_tools=True
assert bpy.ops.fate_handoff.validate()=={'FINISHED'}
res=bpy.ops.fate_handoff.bind_geometry();assert res=={'CANCELLED'},res
q=state();assert q['state']=='FAILED' and not q['output_published'] and not (out/'bound-failed').exists() and Path(q['local_failure_log']).is_file(),q
failed_log=Path(q['local_failure_log'])
# Actual successful existing workflow, same original selected exact source/map.
st.studio_dir=str(out/'studio-export');st.output_dir=str(out/'bound-success');st.trust_tools=True
assert bpy.ops.fate_handoff.validate()=={'FINISHED'};before=state()['staged_receipt']
assert bpy.ops.fate_handoff.bind_geometry()=={'FINISHED'},state()
assert not st.trust_tools
q=state();assert q['state']=='BOUND_GEOMETRY' and q['output_published'],q
bound=out/'bound-success';w=json.loads((bound/'workflow.json').read_text());r=json.loads((bound/'receipt.json').read_text());u=json.loads((bound/'artist-handoff.json').read_text())
assert w['stage']=='bound_geometry' and w['native_loader_verified'] is False and w['native_cook_verified'] is False and w['visual_accepted'] is False and w['signed_project_created'] is False
assert r['rig_rest_preserved'] is True and r['preflight']['checks_pass']
if 'uv0_correspondence' in r:
 uv=u['result']['binder_uv0_correspondence']
 assert uv['receipt_field']=='uv0_correspondence' and not uv['pigment_uv_binding_verified']
 assert uv['verified_rows']==sum(x['status']=='verified' for x in r['uv0_correspondence']['meshes'])
assert u['stage']=='local_bound_geometry_handoff' and u['pigment_semantic_assembly_performed'] is False and u['signed_runtime_materials'] is False and u['result']['pigment_drafts_copied']==3
for name,key in [('character.glb','bound_glb_sha256'),('character.blend','bound_blend_sha256'),('workflow.json','workflow_sha256'),('receipt.json','binder_receipt_sha256')]:
 assert h.sha(bound/name)==u['result'][key]
assert h.sha(bound/'reviewed-pigment-drafts/pigment-manifest.json')==h.sha(p)
for item in manifest['maps']:assert h.sha(bound/'reviewed-pigment-drafts'/item['path'])==item['sha256']==h.sha(p.parent/item['path'])
# Original input digests unchanged (user-owned source/map untouched).
for key,path in [('template',template),('source',out/'studio-export/source.blend'),('mapping',mp),('studio_receipt',out/'studio-export/studio-receipt.json')]:assert h.sha(path)==before['input_files'][key]['sha256']
# Existing extension lifecycle still preserved after handoff. No active jobs.
assert not h.JOBS
assert bpy.ops.preferences.addon_disable(module=module)=={'FINISHED'}
assert not hasattr(bpy.types.Scene,'fate_handoff') and not hasattr(bpy.types,'FATE_PT_handoff') and not hasattr(bpy.types.Scene,'fate_garment') and not hasattr(bpy.types.Scene,'fate_retopo_role')
assert bpy.ops.preferences.addon_enable(module=module)=={'FINISHED'}
assert hasattr(bpy.types.Scene,'fate_handoff') and hasattr(bpy.types,'FATE_PT_handoff') and hasattr(bpy.types.Scene,'fate_garment') and hasattr(bpy.types.Scene,'fate_retopo_role')
assert sc.fate_handoff.studio_dir==str(out/'studio-export') and state()['state']=='BOUND_GEOMETRY'
assert len(sc.fate_pigment_entries)==3
receipt={'actual_installed_version':'0.5.0','synthetic_mock_only':True,'geometry_workflow_existing_bind':True,'selected_input_hashes_preserved':True,'binder_structural_preflight':True,'rig_rest_preserved':True,'raw_reviewed_maps_copied_byte_exact':3,'native_loader_verified':False,'native_cook_verified':False,'signed_project_created':False,'pigment_semantic_assembly_performed':False,'visual_accepted':False,'tests':['actual Studio source/mapping and pigment exports from same portable mock','read-only exact selected receipt validation','occupied output sentinel preserved; direct no-replace publish guard','trust checkbox required','changed mapping bytes revalidation required','mismatched pigment role rejected','tampered raw map rejected','actual existing binder failure leaves requested output absent and local failure log','actual bind workflow verified output/receipt SHA','raw pigment bundle copied byte exact without conversion','all original input hashes unchanged','actual addon disable/re-enable retains staged status and map entries'],'bound_mock_sha256':u['result']['bound_glb_sha256'],'workflow_receipt_sha256':u['result']['workflow_sha256'],'failure_log_sha256':h.sha(failed_log),'optional_uv0_correspondence':u['result'].get('binder_uv0_correspondence')}
(out/'test-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
