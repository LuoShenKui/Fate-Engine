"""Actual isolated Blender synthetic connected skin role handoff test runner.
No original assets, art or native product admission. The stock exporter must
meet the unchanged source/corner/semantic seam-normal verifier or test fails.
"""
import argparse,copy,hashlib,json,subprocess,sys,re
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(x,m):
 if not x:raise AssertionError(m)
def run(blender,script,args,log,positive=True):
 cmd=[str(blender),'--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python',str(script),'--',*map(str,args)]
 p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=60)
 with log.open('x')as f:f.write(p.stdout)
 need((p.returncode==0)==positive,'Actual Blender result differs: '+log.name+' exit='+str(p.returncode)+' '+p.stdout[-1800:])
 return p
def stage(blender,root):
 need(root.parent.is_dir() and not root.exists() and not root.is_symlink(),'Fresh synthetic output directory')
 root.mkdir();fixture=root/'fixture';fixture.mkdir()
 run(blender,HERE/'create_connected_skin_capture_fixture.py',[fixture],root/'fixture.log')
 fixture_blend=fixture/'source.blend';fixture_pin=sha(fixture_blend);mapping=fixture/'mapping.json';blend=root/'simple-material-source.blend';w=root/'reviewed-source.json'
 # Positive exercises actual simple Principled graph JSON material receipt/cold.
 run(blender,HERE/'test_export_connected_skin_handoff.py',['make-source-variant',fixture_blend,fixture_pin,blend,'simple-material'],root/'simple-material-source.log')
 bs,ms=sha(blend),sha(mapping)
 run(blender,HERE/'capture_connected_skin_source.py',[blend,bs,mapping,ms,w],root/'capture.log')
 ws=sha(w);args=[blend,bs,mapping,ms,w,ws];out=root/'artist-split'
 run(blender,HERE/'export_connected_skin_handoff.py',['create',*args,out],root/'create.log')
 r=json.loads((out/'receipt.json').read_text());need(r['source_blend_sha256']==bs and r['source_witness_sha256']==ws and not r['signed_runtime'] and not r['visual_accepted'] and r['actual_split_verify']['source_to_export_exact_positions_and_oriented_triangles'] and r['glb_texture_free'] and r['excluded_scene_count_at_export']>=1 and r['actual_glb_scene_ownership']=={'scene':'FATE_Connected_Skin_Split_Unsigned','scene_count':1,'rig':'SyntheticRig','rig_graph_node_count':6,'bone_count':2,'skin_count':1,'role_nodes':['Fate_Test_body','Fate_Test_head','Fate_Test_neck'],'source_scene_excluded':True} and not r['library_inventory']['images'] and not r['library_inventory']['texts'] and not r['library_inventory']['actions'],'Actual receipt invalid')
 run(blender,HERE/'export_connected_skin_handoff.py',['cold',*args,out],root/'cold.log')
 c=json.loads((out/'cold.json').read_text());need(c['cold_exact'] and c['receipt_sha256']==sha(out/'receipt.json'),'Actual cold receipt invalid')
 original={str(p):sha(p)for p in [fixture_blend,blend,mapping,w,out/'split.glb',out/'split-artist-library.blend',out/'receipt.json',out/'cold.json']}
 neg=[]
 def reject(label,a,diagnostic):
  dest=root/('reject-'+label);p=run(blender,HERE/'export_connected_skin_handoff.py',['create',*a,dest],root/(label+'.log'),False);need(re.search(diagnostic,p.stdout,re.I),'Wrong refusal for '+label+': '+p.stdout[-1800:]);need(not dest.exists(),'Rejected source left stage output');neg.append(label)
 reject('wrong-source-hash',[blend,'0'*64,mapping,ms,w,ws],'Exact reviewed input digest mismatch')
 reject('wrong-mapping-hash',[blend,bs,mapping,'0'*64,w,ws],'Exact reviewed input digest mismatch')
 reject('wrong-witness-hash',[blend,bs,mapping,ms,w,'0'*64],'Exact reviewed input digest mismatch')
 wd=json.loads(w.read_text())
 for label,mut in [('tampered-source-role',lambda d:d['triangles'][0].__setitem__('role','head')),('tampered-weight',lambda d:d['vertices'][0].__setitem__('weights',{'Root':.5,'Child':.5})),('tampered-morph',lambda d:d['vertices'][0]['targets'].__setitem__('FATE_ID_Synthetic',[.002,0.,0.])),('tampered-normal',lambda d:d['triangles'][0]['corners'][0].__setitem__('normal',[.01,.99995,0.])),('tampered-aperture',lambda d:d['apertures']['mouth_aperture'].update(topology='closed',vertex_cycle=[]))]:
  doc=copy.deepcopy(wd);mut(doc);p=root/(label+'.json');p.write_text(json.dumps(doc,separators=(',',':'))+'\n');need(sha(p)!=ws,'Tamper must actually change original witness');reject(label,[blend,bs,mapping,ms,p,sha(p)],'Exact reviewed input digest mismatch|source witness differs|boundary|seam|Disconnected|partial|overlap|Normal|named source weights|morph')
 # Actual saved synthetic source negatives: capture the changed actual
 # source using the existing neutral source witness; export must refuse
 # unsupported hidden material/deform behavior even with fresh valid pins.
 for label in ('image-material','hidden-node-tree-id','hidden-dormant-tree-id','hidden-bone-collection-id','dq','envelopes','masked-lbs','multi-lbs','bbone','nonneutral-pose','muted-shape'):
  variant=root/(label+'-source.blend');vv=root/(label+'-witness.json')
  run(blender,HERE/'test_export_connected_skin_handoff.py',['make-source-variant',blend,bs,variant,label],root/(label+'-source.log'))
  vsha=sha(variant)
  run(blender,HERE/'capture_connected_skin_source.py',[variant,vsha,mapping,ms,vv],root/(label+'-capture.log'))
  reason={'image-material':'Unreviewed image/group/script or dependency material','hidden-node-tree-id':'Nested custom properties/dependency refused: material node tree','hidden-dormant-tree-id':'Dormant material node tree refused','hidden-bone-collection-id':'Nested custom properties/dependency refused: armature bone collection','dq':'Ordinary unmasked vertex LBS','envelopes':'Ordinary unmasked vertex LBS','masked-lbs':'Ordinary unmasked vertex LBS','multi-lbs':'Ordinary unmasked vertex LBS','bbone':'Resolve nonordinary rigid deform bone','nonneutral-pose':'Resolve nonordinary rigid deform bone|Actual neutral posed bone matrix','muted-shape':'Unmasked unmuted neutral Basis-relative source targets'}[label]
  reject(label,[variant,vsha,mapping,ms,vv,sha(vv)],reason)
 # Refuse wrong actual CLI invocation even if an independently exact source
 # and no active file are supplied. No extra action or source write permitted.
 bad=root/'wrong-cli-output'
 cmd=[str(blender),'--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python-use-system-env','--python',str(HERE/'export_connected_skin_handoff.py'),'--','create',*map(str,args),str(bad)]
 pp=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=60)
 (root/'wrong-cli.log').write_text(pp.stdout)
 need(pp.returncode!=0 and not bad.exists() and 'Only exact documented fresh background single-script invocation allowed' in pp.stdout,'Wrong startup CLI did not refuse as expected');neg.append('wrong-cli')
 pp=run(blender,HERE/'export_connected_skin_handoff.py',['cold',*args,out],root/'cold-existing-receipt.log',False);need('Output must be fresh' in pp.stdout,'Unexpected cold receipt refusal');neg.append('cold-existing-receipt')
 need(all(sha(Path(p))==h for p,h in original.items()),'Historical source/output changed after negatives')
 (root/'test-receipt.json').write_text(json.dumps({'actual_synthetic_only':True,'source_sha256':bs,'source_witness_sha256':ws,'actual_split_receipt_sha256':sha(out/'receipt.json'),'actual_cold_receipt_sha256':sha(out/'cold.json'),'negatives':neg,'source_output_immutable':True,'native_rest_ibm_verified':False,'visual_accepted':False},indent=2)+'\n')
def make_source_variant(args):
 import bpy
 from export_connected_skin_handoff import isolated,path,opened_exact
 isolated(__file__)
 source,pin,out,mode=path(args[0],True),args[1],path(args[2],False),args[3]
 need(sha(source)==pin and mode in ('simple-material','image-material','hidden-node-tree-id','hidden-dormant-tree-id','hidden-bone-collection-id','dq','envelopes','masked-lbs','multi-lbs','bbone','nonneutral-pose','muted-shape'),'Exact isolated synthetic variant source required')
 bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);opened_exact(source)
 obj=bpy.data.objects['SyntheticConnectedSkin'];rig=bpy.data.objects['SyntheticRig'];mod=obj.modifiers[0];mat=obj.material_slots[0].material
 if mode=='simple-material':
  mat.use_nodes=True;next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED').inputs['Base Color'].default_value=(.37,.42,.51,1.)
 elif mode=='image-material':
  mat.use_nodes=True;image=bpy.data.images.new('Synthetic_Test_Image',width=2,height=2,alpha=True);node=mat.node_tree.nodes.new('ShaderNodeTexImage');node.image=image
 elif mode=='hidden-node-tree-id':
  mat.use_nodes=True;image=bpy.data.images.new('Synthetic_Hidden_ID_Reference',width=2,height=2,alpha=True);mat.node_tree['SyntheticHiddenImageID']=image;need(mat.node_tree['SyntheticHiddenImageID']==image,'Actual hidden material tree ID reference required')
 elif mode=='hidden-dormant-tree-id':
  mat.use_nodes=True;image=bpy.data.images.new('Synthetic_Dormant_Hidden_ID_Reference',width=2,height=2,alpha=True);mat.node_tree['SyntheticHiddenImageID']=image;mat.use_nodes=False;need(mat.node_tree is not None and mat.node_tree['SyntheticHiddenImageID']==image and not mat.use_nodes,'Actual dormant hidden material tree/Image ID reference required')
 elif mode=='hidden-bone-collection-id':
  col=rig.data.collections.new('Synthetic_Hidden_Bone_Collection');image=bpy.data.images.new('Synthetic_Hidden_Collection_ID_Reference',width=2,height=2,alpha=True);col['SyntheticHiddenImageID']=image;need(col['SyntheticHiddenImageID']==image,'Actual hidden bone collection ID reference required')
 elif mode=='dq':mod.use_deform_preserve_volume=True
 elif mode=='envelopes':mod.use_bone_envelopes=True
 elif mode=='masked-lbs':mod.vertex_group='Root'
 elif mode=='multi-lbs':mod.use_multi_modifier=True
 elif mode=='bbone':rig.data.bones['Root'].bbone_segments=2
 elif mode=='nonneutral-pose':rig.pose.bones['Root'].rotation_mode='XYZ';rig.pose.bones['Root'].rotation_euler[0]=.1
 elif mode=='muted-shape':obj.data.shape_keys.key_blocks['FATE_ID_Synthetic'].mute=True
 bpy.ops.wm.save_as_mainfile(filepath=str(out),compress=True);need(sha(source)==pin,'Source unexpectedly changed')
def main():
 if '--' in sys.argv:
  a=sys.argv[sys.argv.index('--')+1:];need(a[0]=='make-source-variant' and len(a)==5,'Synthetic helper only');make_source_variant(a[1:]);return
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--blender',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();stage(a.blender.resolve(strict=True),a.output.absolute())
if __name__=='__main__':main()
