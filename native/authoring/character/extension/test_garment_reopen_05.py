"""Actual enabled 0.5 backward-compatible cold reopen of 0.4 of portable artist fixture."""
import bpy,addon_utils,sys,importlib,json,hashlib
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:];module,prior_export,out=args;out=Path(out);out.mkdir(parents=True,exist_ok=False)
assert addon_utils.check(module)==(True,True);e=importlib.import_module(module);m=e.garment
assert all(hasattr(bpy.types.Scene,n)for n in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'))
source=Path(bpy.data.filepath);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();h=sha(source)
sc=next(s for s in bpy.data.scenes if s.name.startswith('Artist original independent panel fixture'));dr=next(s for s in bpy.data.scenes if m.DRAFT in s);assert len([o for o in sc.objects if m.TAG in o])==2
for o in sc.objects:
 if m.TAG in o:m.panel_ready(o);assert len(m.source_paths(o))==1
for s in (sc,dr):
 st=s.fate_garment;assert not st.output_dir and not st.review_pattern_path and not st.review_receipt_path
bpy.context.window.scene=dr;d,o,c,cloth=m.inspect_draft(dr);p=json.loads(dr[m.PROOF]);r=json.loads(dr[m.REVIEW]);assert len(d['sewing_edges'])==3 and p['frames']==12 and r['final_gap_m']>.002 and not r['eligible_neutral_review']
f=m.export_manifest(dr,str(out/'reopened-export'));assert sha(f)==sha(prior_export)
assert sha(source)==h
(out/'actual-reopen-receipt.json').write_text(json.dumps({'actual_enabled_extension':'0.5.0','reopened_previous_0.4_portable_fixture':True,'source_fixture_sha256':h,'actual_source_panels_cold_reopened':True,'explicit_paths_persisted':True,'actual_measured_proof_persisted':True,'actual_rejected_D2_readonly_summary_persisted':True,'no_private_input_paths_in_fixture':True,'source_manifest_reexport_sha256':sha(f),'source_manifest_exact_previous_export':True,'all_previous_panels_registered':True,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False},indent=2)+'\n');print('PASS ACTUAL GARMENT COLD REOPEN',sha(f))
