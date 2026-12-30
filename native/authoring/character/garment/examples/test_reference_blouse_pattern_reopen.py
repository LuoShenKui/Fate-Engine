"""Actual cold reopen of standalone artist flat pattern-only example."""
import bpy,addon_utils,importlib,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
module,recipe,output=sys.argv[sys.argv.index('--')+1:];assert addon_utils.check(module)==(True,True);m=importlib.import_module(module).garment;j=json.loads(Path(recipe).read_text());source=Path(bpy.data.filepath);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();h=sha(source)
sc=next(s for s in bpy.data.scenes if s.get('fate_artist_pattern_sample_only'));bpy.context.window.scene=sc
objs={o[m.TAG]:o for o in sc.objects if m.TAG in o};assert len(objs)==9 and set(objs)==set(j['pieces']) and len(sc.objects)==9
assert all(o.type=='MESH'and m.TAG in o for o in bpy.data.objects),'Unexpected nonpattern or original private object in portable sample'
assert not sc.fate_garment.collider and not sc.fate_garment.review_pattern_path and not sc.fate_garment.review_receipt_path and not sc.fate_garment.output_dir
seams={};max_arr=0
for name,o in objs.items():
 f,a,t,pol,bd=m.raw_arrays(o);d=j['pieces'][name];assert [list(v)for v in f]==d['flat_xyz_m'];assert [list(q)for q in t]==[list(q)for q in d['faces']]
 max_arr=max(max_arr,max((v-Vector(x)).length for v,x in zip(a,d['arranged_world_xyz_m'])));assert max_arr<1e-6
 assert o.data.shape_keys.key_blocks[m.FLAT].value==1 and o.data.shape_keys.key_blocks[m.ARR].value==0
 for row in d['seams']:
  key=row['id']+':'+row['side'];actual=m.source_paths(o)[key]['ordered_vertices'];assert actual==row['vertices'];seams.setdefault(row['id'],{})[row['side']]=[(f[i]-f[k]).length for i,k in zip(actual,actual[1:])]
assert len(seams)==18 and all(set(rows)=={'A','B'}and len(rows['A'])==len(rows['B'])for rows in seams.values())
err=max(max(abs(a-b)for a,b in zip(row['A'],row['B']))for row in seams.values());assert err<1e-6;assert sha(source)==h
Path(output).write_text(json.dumps({'scope':'actual cold-reopened artist pattern-only source sample, no original private body or production art','source_pattern_sha256':sha(recipe),'source_portable_blend_sha256':h,'actually_installed_0.4_enabled':True,'panel_count':len(objs),'explicit_matched_seams':len(seams),'actual_flat_coordinates_faces_and_ordered_paths_exact':True,'actual_arranged_coordinates_max_mismatch_m':max_arr,'actual_flat_metric_pair_mismatch_m':err,'portable_no_private_original_objects_or_paths':True,'source_file_unchanged':True,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False},indent=2)+'\n');print('PASS ACTUAL NINE-PANEL PATTERN COLD REOPEN',err,max_arr)
