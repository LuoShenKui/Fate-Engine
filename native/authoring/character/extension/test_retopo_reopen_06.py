"""Actual installed 0.6 fresh reopen of synthetic structural retopo fixture."""
import bpy,sys,json,hashlib,importlib,addon_utils
from pathlib import Path
module='bl_ext.fate_local.fate_authoring';assert addon_utils.check(module)==(True,True);ext=importlib.import_module(module);w=ext.retopo
receipt,out=map(Path,sys.argv[sys.argv.index('--')+1:]);old=json.loads(receipt.read_text());src=Path(bpy.data.filepath);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();h=sha(src);assert h==old['synthetic_fixture_sha256']
assert bpy.context.scene.get('fate_retopo_synthetic_fixture_only') and len(bpy.context.scene.objects)==1
o=bpy.context.scene.objects['Synthetic structural fixture'];r=w.audit(o);assert r==old['synthetic']
assert all(hasattr(bpy.types.Scene,n)for n in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'))
assert bpy.ops.fate_retopo.audit()=={'FINISHED'} and sha(src)==h
with out.open('x')as f:json.dump({'actual_enabled_extension':'0.6.0','synthetic_fixture_sha256':h,'cold_reopened_exact_structural_audit':True,'previous_modules_registered':True,'source_unchanged':True,'native_or_artist_accepted':False},f,indent=2)
print('FATE_0.6_ACTUAL_RETOPO_COLD_REOPEN_PASS')
