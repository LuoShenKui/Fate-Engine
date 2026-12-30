"""Actual Blender artist pattern workflow fixture and rejected D2 review.
Runs against installed unified extension or canonical standalone module.
"""
import bpy,bmesh,sys,json,hashlib,importlib,importlib.util
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index('--')+1:];mode,module_or_path,output,d2pattern,d2receipt,d1receipt=args;out=Path(output);out.mkdir(parents=True,exist_ok=False)
if mode=='standalone':
 spec=importlib.util.spec_from_file_location('fate_artist_garment_test',module_or_path);m=importlib.util.module_from_spec(spec);sys.modules[spec.name]=m;spec.loader.exec_module(m);m.register();ext=None
else:
 import addon_utils
 needmod=module_or_path;assert addon_utils.check(needmod)==(True,True);ext=importlib.import_module(needmod);m=ext.garment
 for n in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'):assert hasattr(bpy.types.Scene,n)
need=lambda x,msg:(_ for _ in()).throw(AssertionError(msg))if not x else None
def digest(o):return m.canonical({'topo':m.topo(o.data),'props':{k:o[k]for k in (m.TAG,m.TOPO,m.SEAMS)},'keys':{k.name:[list(v.co)for v in k.data]for k in o.data.shape_keys.key_blocks},'transform':[[float(o.matrix_world[i][j])for j in range(4)]for i in range(4)],'pins':m.pin_rows(o)})
sc=bpy.context.scene;sc.name='Artist original independent panel fixture';st=sc.fate_garment
def active(o):
 for x in sc.objects:x.select_set(False)
 o.select_set(True);bpy.context.view_layer.objects.active=o
def panel(name,x0,x1):
 p=[(x,y,0)for y in (0,.10,.20)for x in (x0,x1)];f=[(0,1,3,2),(2,3,5,4)];mesh=bpy.data.meshes.new(name);mesh.from_pydata(p,[],f);mesh.update();o=bpy.data.objects.new(name,mesh);sc.collection.objects.link(o);active(o);st.panel_id=name;assert bpy.ops.fate_garment.capture_panel()=={'FINISHED'}
 k=o.data.shape_keys.key_blocks[m.ARR]
 for i,v in enumerate(k.data):v.co=(p[i][0],-.10,1.+p[i][1])
 assert bpy.ops.fate_garment.edit_state(state='FLAT')=={'FINISHED'};assert o.active_shape_key.name==m.FLAT and o.data.shape_keys.key_blocks[m.ARR].value==0
 assert bpy.ops.fate_garment.edit_state(state='ARR')=={'FINISHED'};assert o.active_shape_key.name==m.ARR
 return o
A=panel('Front_Left',-.10,0);B=panel('Front_Right',.001,.101)
def capture(o,path,side):
 active(o);st.seam_id='FrontSeam';st.seam_side=side;bpy.ops.object.mode_set(mode='EDIT');bm=bmesh.from_edit_mesh(o.data);bm.verts.ensure_lookup_table()
 bm.select_mode={'VERT'}
 for v in bm.verts:v.select_set(False)
 for e in bm.edges:e.select_set(False)
 bm.select_history.clear()
 E={tuple(sorted((a,b)))for a,b in zip(path,path[1:])}
 for e in bm.edges:
  if tuple(sorted(v.index for v in e.verts))in E:e.select_set(True)
 bm.select_history.add(bm.verts[path[0]]);bmesh.update_edit_mesh(o.data)
 assert bpy.ops.fate_garment.capture_seam_path()=={'FINISHED'};bpy.ops.object.mode_set(mode='OBJECT')
 assert m.source_paths(o)['FrontSeam:'+side]['ordered_vertices']==path
capture(A,[1,3,5],'A');capture(B,[0,2,4],'B')
# Explicit clear+recapture preserves other source data; path only changes.
active(B);st.seam_id='FrontSeam';st.seam_side='B';before=digest(B);assert bpy.ops.fate_garment.clear_seam_path()=={'FINISHED'};assert m.source_paths(B)=={};assert bpy.ops.fate_garment.undo_seam_edit()=={'FINISHED'};assert digest(B)==before
assert bpy.ops.fate_garment.clear_seam_path()=={'FINISHED'};capture(B,[0,2,4],'B');assert digest(B)==before
for o,ids in [(A,[4,5]),(B,[4,5])]:g=o.vertex_groups.new(name=m.PIN);g.add(ids,.65,'REPLACE')
# Real body collider fixture, artist panels stand in front, no contact.
bpy.ops.mesh.primitive_cube_add(size=1,location=(0,.03,1.10));co=bpy.context.object;co.name='Body collider fixture';co.scale=(.25,.06,.30);st.collider=co;st.frames=12
def choose():
 for o in sc.objects:o.select_set(o in (A,B))
 bpy.context.view_layer.objects.active=A
choose();bpy.context.view_layer.update();doc,_,_=m.collect([A,B],co,bpy.context.evaluated_depsgraph_get(),12);assert len(doc['sewing_edges'])==3 and doc['initial_body_pairs']==0 and len(doc['panels'])==2
source_initial={o.name:digest(o)for o in (A,B)};initial_scene=(sc.frame_start,sc.frame_end,sc.render.fps)
def reject(f,phrase):
 try:f()
 except (m.GuardError,ValueError,RuntimeError,OSError)as e:assert phrase in str(e),(phrase,e);return
 raise AssertionError('Expected rejection '+phrase)
neg={}
# Guard stale explicit undo: a manually changed path cannot silently be
# overwritten by the previous operation. Restore only test mutation.
raw=B[m.SEAMS];B[m.SEAMS]='{}';reject(lambda:m.undo_path(B),'refusing stale undo');assert B[m.SEAMS]=='{}';B[m.SEAMS]=raw;neg['stale_seam_undo']=True
# Pin conflict and flat metric mismatch reject before staging; no mutation
# by validation. Then restore artist edits.
g=B.vertex_groups[m.PIN];g.add([4],.25,'REPLACE');reject(lambda:m.collect([A,B],co,bpy.context.evaluated_depsgraph_get(),12),'Conflicting structural seam');g.add([4],.65,'REPLACE');neg['conflicting_pin']=True
k=B.data.shape_keys.key_blocks[m.FLAT];old=k.data[2].co.copy();k.data[2].co.y+=.008
reject(lambda:m.collect([A,B],co,bpy.context.evaluated_depsgraph_get(),12),'Flat seam edge-length mismatch');k.data[2].co=old;neg['metric_mismatch']=True
raw=B[m.SEAMS];r=json.loads(raw);r['FrontSeam:B']['ordered_vertices']=[0,2];B[m.SEAMS]=json.dumps(r);reject(lambda:m.collect([A,B],co,bpy.context.evaluated_depsgraph_get(),12),'Mismatched seam vertex count');B[m.SEAMS]=raw;neg['vertex_count_mismatch']=True
r=json.loads(raw);r['FrontSeam:B']['ordered_vertices']=[0,3,4];B[m.SEAMS]=json.dumps(r);reject(lambda:m.collect([A,B],co,bpy.context.evaluated_depsgraph_get(),12),'no longer boundary');B[m.SEAMS]=raw;neg['nonboundary_path']=True
# Actual initial collision fixture intersects the artist panels.
z=bpy.data.meshes.new('Crossing triangle collider');z.from_pydata([(-.05,-.15,1.05),(-.05,-.05,1.05),(-.05,-.1,1.16)],[],[(0,1,2)]);z.update();bad=bpy.data.objects.new('Crossing triangle collider',z);sc.collection.objects.link(bad)
reject(lambda:m.collect([A,B],bad,bpy.context.evaluated_depsgraph_get(),12),'Initial arranged panels intersect');neg['initial_body_intersection']=True
assert {o.name:digest(o)for o in (A,B)}==source_initial
choose();assert bpy.ops.fate_garment.validate_pattern()=={'FINISHED'};assert bpy.ops.fate_garment.stage_draft()=={'FINISHED'};draft=bpy.context.scene;assert draft!=sc and m.DRAFT in draft;assert {o.name:digest(o)for o in (A,B)}==source_initial and (sc.frame_start,sc.frame_end,sc.render.fps)==initial_scene
d,o,c,cloth=m.inspect_draft(draft);k=o.data.shape_keys.key_blocks[m.FLAT];old=k.data[0].co.copy();k.data[0].co.x+=.003;reject(lambda:m.inspect_draft(draft),'Draft flat rest changed');k.data[0].co=old;neg['draft_source_drift']=True
# Actual draft pin and finite sewing force tamper guards before simulation.
pg=o.vertex_groups[m.PIN];pi=int(next(iter(d['pins'])));pw=d['pins'][str(pi)];pg.add([pi],.17,'REPLACE');reject(lambda:m.inspect_draft(draft),'Draft artist pin groups changed');pg.add([pi],pw,'REPLACE');neg['draft_pin_drift']=True
cloth.settings.sewing_force_max=31.;reject(lambda:m.inspect_draft(draft),'physical contract modified');cloth.settings.sewing_force_max=30.;neg['sewing_force_drift']=True
# Explicit manifest seam-edge mismatch cannot be silently used; exact
# actual staged mesh remains untouched and original manifest restored.
saved=draft[m.DRAFT];j=json.loads(saved);j['sewing_edges']=j['sewing_edges'][:-1];draft[m.DRAFT]=json.dumps(j);reject(lambda:m.inspect_draft(draft),'loose sewing edge mapping changed');draft[m.DRAFT]=saved;neg['loose_seam_mapping_drift']=True
assert bpy.ops.fate_garment.simulate_draft()=={'FINISHED'};pr=json.loads(draft[m.PROOF]);assert len(pr['rows'])==12 and all(x['body_pairs']>=0 and x['nonseam_self_pairs']>=0 for x in pr['rows'])
reject(lambda:m.simulate(draft,bpy.context),'already has a measured receipt');neg['stale_cache_rerun']=True
st=draft.fate_garment;st.output_dir=str(out/'artist-export');assert bpy.ops.fate_garment.export_draft()=={'FINISHED'};p=out/'artist-export/fate-garment-draft.json';h=hashlib.sha256(p.read_bytes()).hexdigest();reject(lambda:m.export_manifest(draft,str(out/'artist-export')),'NEW output folder');assert hashlib.sha256(p.read_bytes()).hexdigest()==h;neg['occupied_output']=True
# Read-only measured production-source D2 negative import verifies exact
# recipe binding, no source mesh loaded or overwritten.
st.review_pattern_path=d2pattern;st.review_receipt_path=d2receipt;assert bpy.ops.fate_garment.import_review()=={'FINISHED'};review=json.loads(draft[m.REVIEW]);assert not review['eligible_neutral_review']and review['final_gap_m']>.002;save_review=draft[m.REVIEW]
reject(lambda:m.import_review(draft,d2pattern,d1receipt),'provenance mismatch');assert draft[m.REVIEW]==save_review;neg['wrong_actual_receipt']=True
assert {o.name:digest(o)for o in (A,B)}==source_initial
if ext:
 assert bpy.ops.preferences.addon_disable(module=module_or_path)=={'FINISHED'}
 for n in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'):assert not hasattr(bpy.types.Scene,n)
 assert bpy.ops.preferences.addon_enable(module=module_or_path)=={'FINISHED'}
 for n in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'):assert hasattr(bpy.types.Scene,n)
 assert m.DRAFT in draft and m.PROOF in draft and m.REVIEW in draft
else:
 m.unregister();assert not hasattr(bpy.types.Scene,'fate_garment');m.register();assert hasattr(bpy.types.Scene,'fate_garment');assert m.DRAFT in draft and m.PROOF in draft and m.REVIEW in draft
receipt={'actual_installed_version':'0.5.0'if ext else None,'mode':mode,'actual_blender_version':bpy.app.version_string,'actual_artist_panel_count':2,'actual_ordered_seam_pairs':3,'actual_flat_arranged_shape_keys':True,'actual_source_clear_recapture_and_one_step_undo_exact':True,'actual_original_source_geometry_scene_unchanged':True,'actual_draft_simulation':pr,'actual_read_only_D2_rejection_review':review,'expected_negative_guards':neg,'enable_disable_reenable':True,'all_prior_panels_preserved':bool(ext),'public_fixture_has_no_owner_private_asset_or_pixels':True,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
(out/'actual-garment-studio-test-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
# Public test fixture stores only source geometry created here and review
# SHA/metrics; remove local path input text, no owner-private file paths.
for scene in bpy.data.scenes:
 s0=scene.fate_garment;s0.output_dir='';s0.review_pattern_path='';s0.review_receipt_path=''
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-garment-studio-artist-fixture.blend'),compress=True)
print('PASS ACTUAL ARTIST GARMENT STUDIO',json.dumps({'actual_frames':pr['frames'],'actual_final_gap_mm':pr['rows'][-1]['max_seam_gap_m']*1000,'measured_source_gate_pass':pr['source_contact_and_seam_gate_pass'],'negative_guards':neg,'D2_rejected_gap_mm':review['final_gap_m']*1000,'all_prior_panels':bool(ext)}))
