"""CC0 standard adult anatomy candidate v0 (not original Fate-authored sculpt).
Metadata/camera-only derivative of exact existing source; no stylization, rig,
geometry changes, private image or new texture. Private neutral clay review.
"""
import bpy,sys,json,hashlib,math,struct,collections,subprocess
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
UP='3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137';ZIP='811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515';SRC='d3e8356f835729c653bde32beae2f1f12648ee72374af5d56cdbd50aa2249c58';SR='1bafdc6af31401f2d7ec02f71fe1d4dfe87a4c8490457863bdc997c155697172'
NAMES={'Fate_Artist_CC0_Adult_ConnectedBody_Draft':('GEO-body_female_realistic','993306f67641f3a0ec6c78c43dba95aa6e0fa9857961c7d0ff03001253dae1fc',10582,10590),'Fate_Artist_CC0_Eye_L_Draft':('GEO-body_female_realistic.eye.L','2b4eccc6bde103ad5cfc936bd9c7af0547a4df5a22c2c87503813bbe2a57481e',546,544),'Fate_Artist_CC0_Eye_R_Draft':('GEO-body_female_realistic.eye.R','4b252b0adc5aa65552aeb9b089c64d71a33f718cf3c7731b12d1c69017849cf6',546,544)}
EXTRACTOR='eb28d755466bcbd71a26e772d6b313b97cacfe959c879fbb72669ed8c599c31f'
HIST='42f945ea455fc66d533bbd4d4548122d860aab18bada91ab828f097c76a938f3';EXACT_SOURCE_MESH_STATE='20f951e47ae80c897502eebff024de600e0f2be1bd710304705107cd95e29037';EXACT_SOURCE_HEAD_CAMERAS='d82442f4afa72eafc335081719a48a7c8f839a1454dc14d60f9e720efbe0c1bc'
BODY=next(iter(NAMES));BASENAME='Fate-CC0-Standard-Anatomy-Base-v0-DRAFT.blend';ANGLES=(('front',0),('quarter',45),('profile',90),('rear',180));LIC={'id':'CC0-1.0','source_title':'Blender Studio/community Human Base Meshes v1.4.1','official_asset_index':'https://www.blender.org/download/demo-files/','official_archive':'https://download.blender.org/demo/asset-bundles/human-base-meshes/human-base-meshes-bundle-v1.4.1.zip','upstream_archive_sha256':ZIP,'upstream_blend_sha256':UP,'source_adult_mesh_digest':NAMES[BODY][1],'not_fate_original_sculpt':True}
def need(c,m):
 if not c:raise ValueError(m)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def canonical(p):
 need(p.is_file()and p.resolve(strict=True)==p,'Canonical immutable input file required');return p

def fresh_out(p):
 need(not p.exists()and not p.is_symlink()and p.parent.resolve(strict=True)==p.parent,'Fresh private output only');p.mkdir(mode=0o700)

def source_guard(source,receipt,upstream,historical=None):
 source_sha=sha(canonical(source));receipt_sha=sha(canonical(receipt));need(sha(canonical(upstream))==UP,'Exact licensed upstream only');x=json.loads(receipt.read_text())
 if historical is None:need(source_sha==SRC and receipt_sha==SR,'Exact previously verified derivative required; recovery is explicit mode only')
 else:
  need(sha(canonical(historical))==HIST,'Exact repository historical source receipt required');h=json.loads(historical.read_text());need({k:v for k,v in x.items()if k!='draft_source_sha256'}=={k:v for k,v in h.items()if k!='draft_source_sha256'},'Recovered derivative must reproduce all historical non-save metadata')
 need(x['draft_source_sha256']==source_sha and x['source_upstream_blend_sha256']==UP and x['selective_source_sha256']==UP and x['license']=='CC0' and x['connected_body_vertices']==10582 and x['body_source_topology_unchanged']and not x['native_skin_bound']and not x['visual_accepted']and not x['retained_user_reference'],'Exact licensed derivative/source receipt mismatch');return x

def recovered_proof(mesh,cams):
 keys=('actual_raw_geometry_sha256','vertices','polygons','matrix_world','parent','modifiers','uv_layers');need(digest({n:{k:v[k]for k in keys}for n,v in mesh.items()})==EXACT_SOURCE_MESH_STATE,'Exact actual standard source mesh/UV/Multires/world state mismatch');need(digest({n:v for n,v in cams.items()if n.startswith('Fate_Adult_Anatomy_')})==EXACT_SOURCE_HEAD_CAMERAS,'Exact actual standard source head camera state mismatch')

def open_only(p):
 bpy.ops.wm.open_mainfile(filepath=str(canonical(p)),use_scripts=False);s=bpy.context.scene;need(Path(bpy.data.filepath).resolve()==p and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,'Exact fresh no-autoexec source only');need(not bpy.data.libraries and not bpy.data.texts and not any(im.packed_file or im.source=='FILE' for im in bpy.data.images),'Unexpected external/reference content');need({o.name for o in s.objects if o.type=='MESH'}==set(NAMES) and all(o.type in ('MESH','CAMERA')for o in s.objects) and len(bpy.data.scenes)==1 and set(bpy.data.objects)==set(s.objects) and set(bpy.data.meshes)=={o.data for o in s.objects if o.type=='MESH'} and set(bpy.data.cameras)=={o.data for o in s.objects if o.type=='CAMERA'} and not bpy.data.actions and not bpy.data.armatures and not bpy.data.curves and not bpy.data.lights and not bpy.data.materials and not bpy.data.node_groups,'Exact global selected adult anatomy and review camera inventory only');need(not any(o.type=='ARMATURE'for o in s.objects),'No native rig claimed');bpy.context.view_layer.update();return s

def snapshot(s):
 audit={}
 for n,(up,dig,vc,fc)in NAMES.items():
  o=s.objects[n];m=o.data;need(o.type=='MESH'and o.mode=='OBJECT'and not o.animation_data and not o.constraints and not m.shape_keys and not o.vertex_groups and not m.materials,'Unmodified unbound neutral mesh expected: '+n);need(o.get('source_upstream_object')==up and o.get('source_license')=='CC0'and o.get('source_upstream_blend_sha256')==UP and o.get('fate_artist_draft_only'),'Explicit upstream source provenance missing');r={'vertices':[list(v.co)for v in m.vertices],'faces':[list(p.vertices)for p in m.polygons]};need(digest(r)==dig and len(m.vertices)==vc and len(m.polygons)==fc,'Upstream geometry digest changed: '+n)
  faces=[tuple(p.vertices)for p in m.polygons];edges=collections.Counter(tuple(sorted((a,b)))for f in faces for a,b in zip(f,f[1:]+f[:1]));adj=[set()for v in m.vertices]
  for a,b in edges:adj[a].add(b);adj[b].add(a)
  seen={0};todo=[0]
  while todo:
   for j in adj[todo.pop()]-seen:seen.add(j);todo.append(j)
  need(len(seen)==vc and all(k==2 for k in edges.values()),'Raw body/eye connectivity/manifold changed');mods=[{'name':q.name,'type':q.type,'levels':q.levels,'render_levels':q.render_levels,'total_levels':q.total_levels,'show_viewport':q.show_viewport,'show_render':q.show_render}for q in o.modifiers];need(mods==([{'name':'Multires','type':'MULTIRES','levels':3,'render_levels':3,'total_levels':3,'show_viewport':True,'show_render':True}]if n==BODY else []),'Exact untouched upstream Multires state expected');m.calc_loop_triangles();v=[o.matrix_world@p.co for p in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];norms=[(v[b]-v[a]).cross(v[c]-v[a]).length*.5 for a,b,c in t];need(min(norms)>0,'Actual raw nondegenerate mesh required');tree=BVHTree.FromPolygons(v,t,all_triangles=True);pairs={(i,j)for i,j in tree.overlap(tree)if i<j and not set(t[i])&set(t[j])}
  audit[n]={'actual_raw_geometry_sha256':dig,'vertices':vc,'polygons':fc,'quads':sum(len(q)==4 for q in faces),'triangles_after_tessellation':len(t),'connected_vertices':len(seen),'boundary_or_nonmanifold_edge_count':sum(k!=2 for k in edges.values()),'minimum_actual_raw_triangle_area_m2':min(norms),'raw_nonadjacent_BVH_candidate_pairs':len(pairs),'raw_pair_test_note':'Inherited source diagnostic; not continuous collision or production admission; no geometry repair performed.','matrix_world':[list(row)for row in o.matrix_world],'parent':o.parent.name if o.parent else None,'modifiers':mods,'uv_layers':[[q.name,digest([list(a.uv)for a in q.data])]for q in m.uv_layers],'shape_key_count':0,'named_vertex_group_count':0,'material_count':0,'world_bounds':[[min(q[i]for q in v)for i in range(3)],[max(q[i]for q in v)for i in range(3)]]}
 need(s.objects[BODY].parent is None and s.objects['Fate_Artist_CC0_Eye_L_Draft'].parent==s.objects[BODY]and s.objects['Fate_Artist_CC0_Eye_R_Draft'].parent==s.objects[BODY],'Exact upstream ocular parent relationship required');return audit

def camera_state(s):return {o.name:{'matrix_world':[list(r)for r in o.matrix_world],'ortho_scale':o.data.ortho_scale,'type':o.data.type}for o in s.objects if o.type=='CAMERA'}

def prepare(source,receipt,upstream,out,historical=None):
 source_sha=sha(canonical(source));receipt_sha=sha(canonical(receipt));prior=source_guard(source,receipt,upstream,historical);fresh_out(out);s=open_only(source);before=snapshot(s);cams=camera_state(s);recovered_proof(before,cams);need(set(cams)=={'Fate_Adult_Anatomy_'+n for n,a in ANGLES},'Exact prior anatomical review cameras expected');bb=before[BODY]['world_bounds'];height=bb[1][2]-bb[0][2];need(abs(height-prior['metrics']['height_m'])<1e-6,'Exact grounded source body height mismatch');target=Vector((0,(bb[0][1]+bb[1][1])*.5,(bb[0][2]+bb[1][2])*.5));cl=bpy.data.collections.new('Fate_CC0_Standard_Base_Full_Body_Review');s.collection.children.link(cl)
 for label,angle in ANGLES:
  a=math.radians(angle);name='Fate_StandardBase_Full_'+label;d=bpy.data.cameras.new(name);o=bpy.data.objects.new(name,d);cl.objects.link(o);d.type='ORTHO';d.ortho_scale=height*1.12;o.location=target+Vector((math.sin(a)*3,-math.cos(a)*3,0));o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
 s['fate_artist_provenance']='Licensed upstream CC0 real adult anatomical base candidate, not Fate-authored geometry or production art. Exact unstyled source maintained.';s['fate_cc0_standard_anatomy_base_candidate']=True;s['fate_cc0_standard_anatomy_base_version']='v0';s['fate_cc0_standard_anatomy_source_sha256']=source_sha;s['fate_workspace_stageable']=False;s['fate_base_geometry_accepted']=False;s['fate_art_accepted']=False;s['fate_native_accepted']=False;s['fate_base_morph_authored']=False
 for o in (s.objects[n]for n in NAMES):o['fate_art_staged']=False;o['fate_cc0_standard_base_candidate']=True
 bpy.context.view_layer.update();after=snapshot(s);need(before==after,'Body/eyes/Multires/UV/matrices changed');review=camera_state(s);need(all(review[k]==v for k,v in cams.items()),'Existing head review cameras changed');need(json.loads(json.dumps(after,allow_nan=False))==after and json.loads(json.dumps(review,allow_nan=False))==review,'Canonical serialized cold geometry/camera witness required before save');target_file=out/BASENAME;bpy.context.preferences.filepaths.save_version=0;bpy.ops.wm.save_as_mainfile(filepath=str(target_file),compress=True);need(source_guard(source,receipt,upstream,historical)==prior and sha(source)==source_sha and sha(receipt)==receipt_sha,'Original exact source changed');record={'kind':'cc0_licensed_standard_adult_anatomy_base_candidate_v0','provenance':LIC,'original_derivative_sha256':source_sha,'original_derivative_receipt_sha256':receipt_sha,'explicit_recovery_mode':historical is not None,'historical_reference_receipt_sha256':HIST if historical is not None else None,'recovered_multires_displacement_identity_verified':False,'recovered_evaluated_geometry_identity_verified':False,'recovered_blender_container_identity_verified':False,'recovery_scope':'Exact raw mesh/UV/rest/Multires settings/head cameras; fresh trusted official extraction only, no cross-save displacement/evaluated/container identity claim.','exact_source_mesh_state_sha256':EXACT_SOURCE_MESH_STATE,'exact_source_head_camera_state_sha256':EXACT_SOURCE_HEAD_CAMERAS,'candidate_blend_sha256':sha(target_file),'raw_geometry_unchanged':True,'source_multires_unchanged':True,'all_existing_head_cameras_unchanged':True,'actual_body_height_m':height,'source_head_to_body_ratio':height/prior['metrics']['head_height_m'],'actual_neutral_source_metrics':prior['metrics'],'mesh_state':after,'cameras':review,'new_geometry_created':False,'native_rig_bound':False,'identity_morph_authored':False,'base_geometry_accepted':False,'artist_accepted':False,'native_accepted':False,'stageable':False};(out/'base-source-receipt.json').write_text(json.dumps(record,indent=2)+'\n');print('ACTUAL CC0 LICENSED STANDARD BASE CANDIDATE SAVED')

def cold_render(source,receipt,upstream,candidate,base_receipt,out,historical=None):
 source_sha=sha(canonical(source));receipt_sha=sha(canonical(receipt));prior=source_guard(source,receipt,upstream,historical);r=json.loads(canonical(base_receipt).read_text());need(canonical(candidate).name==BASENAME and sha(candidate)==r['candidate_blend_sha256'] and r['original_derivative_sha256']==source_sha and r['original_derivative_receipt_sha256']==receipt_sha and r['explicit_recovery_mode']==(historical is not None) and r['provenance']==LIC and not r['stageable'] and not r['base_geometry_accepted'],'Exact private candidate receipt required');fresh_out(out);s=open_only(candidate);need(s.get('fate_cc0_standard_anatomy_base_candidate')and not s.get('fate_workspace_stageable')and not s.get('fate_art_accepted') and not bpy.data.use_autopack,'Cold nonstageable candidate required');mesh=snapshot(s);cams=camera_state(s);recovered_proof(mesh,cams);need(mesh==r['mesh_state']and cams==r['cameras'],'Independent cold actual geometry or cameras disagree');(out/'cold-source-receipt.json').write_text(json.dumps({'source_receipt_sha256':sha(base_receipt),'candidate_blend_sha256':sha(candidate),'raw_mesh_and_camera_cold_exact':True,'upstream_multires3_settings_preserved':True,'cross_recovery_multires_displacement_identity_verified':False,'cross_recovery_evaluated_geometry_identity_verified':False,'no_rig_no_morph_no_art_acceptance':True,'stageable':False},indent=2)+'\n')
 # Review-only change to existing actual Multires level2, never save after.
 body=s.objects[BODY];m=body.modifiers[0];m.levels=m.render_levels=2;s.render.engine='BLENDER_WORKBENCH';s.render.threads_mode='FIXED';s.render.threads=1;s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG';s.render.film_transparent=False;sh=s.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.64,.62,.60);sh.show_cavity=True;sh.show_shadows=True;sh.show_object_outline=False;s.display.render_aa='8';sh.background_type='WORLD'
 if s.world is None:s.world=bpy.data.worlds.new('NeutralClay')
 s.world.color=(.18,.18,.18);rows=[]
 # Full-body public-review frame is a flat opaque technical silhouette,
 # deliberately no anatomical surface detail below the head. Exact geometry
 # remains fully editable and its raw anatomy is audited privately.
 for scope,prefix in (('head-and-shoulders','Fate_Adult_Anatomy_'),('full-standard-anatomy-silhouette','Fate_StandardBase_Full_')):
  if scope=='full-standard-anatomy-silhouette':
   sh.light='FLAT';sh.show_cavity=False;sh.show_shadows=False;sh.show_specular_highlight=False;sh.single_color=(.54,.57,.61)
  for label,a in ANGLES:
   o=s.objects[prefix+label];s.camera=o;f=out/(scope+'-'+label+'.png');s.render.filepath=str(f);bpy.ops.render.render(write_still=True);head=f.read_bytes()[:24];need(head[:8]==b'\x89PNG\r\n\x1a\n'and struct.unpack('>II',head[16:24])==(720,720),'Actual PNG capture missing');rows.append({'scope':scope,'display_mode':'neutral_clay_head' if scope=='head-and-shoulders' else 'flat_opaque_full_body_silhouette_no_anatomical_surface_detail','view':label,'angle':a,'file':f.name,'sha256':sha(f),'camera':r['cameras'][o.name]})
 need(sha(candidate)==r['candidate_blend_sha256']and source_guard(source,receipt,upstream,historical)==prior and sha(source)==source_sha and sha(receipt)==receipt_sha,'Immutable source mutated in actual review');(out/'neutral-clay-review-receipt.json').write_text(json.dumps({'kind':'actual_licensed_standard_anatomy_candidate_body_head_neutral_clay','candidate_blend_sha256':sha(candidate),'exact_unstyled_geometry':True,'actual_preview_multires_level':2,'saved_upstream_multires_level':3,'frames':rows,'source_files_unchanged':True,'anatomy_technical_review_only':True,'full_body_surface_detail_rendered':False,'base_geometry_accepted':False,'art_accepted':False,'native_accepted':False},indent=2)+'\n');print('ACTUAL LICENSED STANDARD BASE NEUTRAL REVIEW COMPLETE')


def recovery_inputs(archive,upstream,historical,extractor):
    # Explicit trusted local quiescent files only. This workflow is not an
    # arbitrary Blender-file authenticity verifier. Only the exact official
    # archive/extracted upstream and exact repository extractor/historical
    # metadata may enter the fresh output directory.
    expected={archive:ZIP,upstream:UP,historical:HIST,extractor:EXTRACTOR}
    need(all(sha(canonical(p))==h for p,h in expected.items()),'Exact official archive/upstream/extractor/historical receipt required')
    return expected

def recover(archive,upstream,historical,extractor,root):
    pins=recovery_inputs(archive,upstream,historical,extractor);fresh_out(root)
    generated=root/'generated-derivative';need(not generated.exists(),'Fresh extraction output must be absent')
    blender=Path(bpy.app.binary_path).resolve(strict=True)
    cmd=[str(blender),'--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','9','--python',str(extractor),'--',str(upstream),str(upstream),str(generated)]
    proc=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
    (root/'derivative-extraction.log').write_bytes(proc.stdout);need(proc.returncode==0,'Exact isolated official source extraction refused; preserve log, no candidate')
    source=generated/'Fate-adult-connected-CC0-neutral-art-source-DRAFT.blend';receipt=generated/'receipt.json';need({x.name for x in generated.iterdir()}=={source.name,receipt.name},'Unexpected generated anatomy source inventory')
    prior=source_guard(source,receipt,upstream,historical);prepare(source,receipt,upstream,root/'base',historical)
    candidate=root/'base'/BASENAME;base_receipt=root/'base'/'base-source-receipt.json';need(all(sha(p)==h for p,h in pins.items()) and sha(source)==prior['draft_source_sha256'],'Immutable official source changed')
    manifest={'kind':'fresh_trusted_official_cc0_anatomy_base_recovery','official_archive_sha256':ZIP,'official_upstream_sha256':UP,'repository_extractor_sha256':EXTRACTOR,'historical_receipt_sha256':HIST,'generated_derivative_sha256':sha(source),'generated_derivative_receipt_sha256':sha(receipt),'extraction_log_sha256':sha(root/'derivative-extraction.log'),'new_candidate_sha256':sha(candidate),'new_candidate_receipt_sha256':sha(base_receipt),'raw_mesh_uv_world_settings_cameras_exact':True,'cross_recovery_multires_displacement_identity_verified':False,'cross_recovery_evaluated_geometry_identity_verified':False,'cross_recovery_blender_container_identity_verified':False,'art_accepted':False,'stageable':False}
    (root/'recovery-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');print('Fresh trusted official raw source recovery prepared, candidate cold review still required')

def cold_recovered(archive,upstream,historical,extractor,root,manifest_sha,out):
    pins=recovery_inputs(archive,upstream,historical,extractor);need(root.resolve(strict=True)==root and root.is_dir(),'Exact private recovery directory required');mp=canonical(root/'recovery-manifest.json');need(sha(mp)==manifest_sha,'Exact prior trusted recovery manifest digest required');m=json.loads(mp.read_text());need(m['kind']=='fresh_trusted_official_cc0_anatomy_base_recovery' and m['official_archive_sha256']==ZIP and m['official_upstream_sha256']==UP and m['repository_extractor_sha256']==EXTRACTOR and m['historical_receipt_sha256']==HIST and not m['stageable'],'Exact prior recovery scope')
    source=canonical(root/'generated-derivative'/'Fate-adult-connected-CC0-neutral-art-source-DRAFT.blend');receipt=canonical(root/'generated-derivative'/'receipt.json');candidate=canonical(root/'base'/BASENAME);base_receipt=canonical(root/'base'/'base-source-receipt.json');need(sha(source)==m['generated_derivative_sha256'] and sha(receipt)==m['generated_derivative_receipt_sha256'] and sha(candidate)==m['new_candidate_sha256'] and sha(base_receipt)==m['new_candidate_receipt_sha256'] and sha(canonical(root/'derivative-extraction.log'))==m['extraction_log_sha256'],'Exact prior generated derivatives/receipts required')
    cold_render(source,receipt,upstream,candidate,base_receipt,out,historical);need(all(sha(p)==h for p,h in pins.items()) and sha(mp)==manifest_sha,'Trusted recovery inputs changed')

if __name__=='__main__':
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count('--')==1,'Exact fresh background no-autoexec CLI required');flags=sys.argv[1:sys.argv.index('--')];need(flags[:-1]==['--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python']and Path(flags[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),'Exact isolated command required');args=sys.argv[sys.argv.index('--')+1:];mode=args[0]
    need((mode,len(args))in [('prepare',5),('cold_render',7),('recover',6),('cold_recovered',8)],'Explicit exact historical or fresh trusted official recovery mode only')
    if mode=='prepare':prepare(*map(Path,args[1:]))
    elif mode=='cold_render':cold_render(*map(Path,args[1:]))
    elif mode=='recover':recover(*map(Path,args[1:]))
    else:cold_recovered(*map(Path,args[1:6]),args[6],Path(args[7]))
