"""Synthetic actual regression for final one-piece neutral-LBS eyelid review.
No character art, native pose/Cook/signing, no old-index artist transfer.
"""
import argparse,hashlib,json,subprocess,sys,re
from pathlib import Path
HERE=Path(__file__).resolve().parent;ART=HERE.parent/'authoring/character'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(c,m):
 if not c:raise AssertionError(m)
def run(blender,script,args,log,reason=None,prefile=None):
 cmd=[str(blender),'--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python',str(script),'--',*map(str,args)]
 if prefile is not None:cmd=[str(blender),'--factory-startup','--disable-autoexec','-b',str(prefile),'-t','1','--python-exit-code','2','--python',str(script),'--',*map(str,args)]
 p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=60)
 with log.open('x')as f:f.write(p.stdout)
 need((p.returncode==0)==(reason is None),'Actual Blender result differs '+log.name+' '+p.stdout[-1800:])
 if reason:need(re.search(reason,p.stdout,re.I),'Unexpected actual refusal '+log.name+' '+p.stdout[-1800:])
 return p
def stage(blender,root):
 need(root.parent.is_dir() and not root.exists()and not root.is_symlink(),'Fresh synthetic output required');root.mkdir();old=root/'old-head-fixture';old.mkdir()
 run(blender,HERE/'test_artist_eyelid_review.py',[old],root/'old-head-fixture.log')
 old_source=old/'blink-source.blend';old_pin=sha(old_source)
 run(blender,Path(__file__).resolve(),['build',old_source,old_pin,root],root/'connected-fixture.log')
 source=root/'connected.blend';mapping=root/'mapping.json';ms=sha(mapping);neg=[]
 def capture(name):
  p=root/(name+'.blend');w=root/(name+'-source-witness.json');bs=sha(p)
  run(blender,ART/'capture_connected_skin_source.py',[p,bs,mapping,ms,w],root/(name+'-capture.log'))
  return p,bs,w,sha(w)
 src,bs,w,ws=capture('connected')
 retopo=root/'connected-retopo.json';blink=root/'connected-blink.json'
 def audit_args(s,bs,w,ws,out):return ['audit_connected',s,bs,'SyntheticConnectedEyelids',mapping,ms,w,ws,out]
 run(blender,ART/'fate_face_retopology_workbench.py',audit_args(src,bs,w,ws,retopo),root/'connected-retopo.log')
 rt=json.loads(retopo.read_text());need(rt['connected_skin_neutral']['profile']=='connected_skin_neutral' and rt['connected_skin_neutral']['actual_head_neck_seam_edges']>0,'Actual final connected seam receipt missing')
 def blink_args(s,bs,rt,rs,w,ws,out):return ['connected',s,bs,rt,rs,'Artist_Blink','Synthetic_EyeProxy_L','Synthetic_EyeProxy_R',mapping,ms,w,ws,out]
 run(blender,ART/'fate_artist_eyelid_review.py',blink_args(src,bs,retopo,sha(retopo),w,ws,blink),root/'connected-blink.log')
 br=json.loads(blink.read_text());need(br['source_sampled_geometry_pass'] and br['sample_count']==9 and br['connected_skin_neutral']['actual_evaluated_sample_count']==9 and br['connected_skin_neutral']['actual_evaluated_max_position_error_m']<=1e-6 and br['connected_skin_neutral']['actual_static_proxy_sample_count']==9 and set(br['connected_skin_neutral']['actual_static_proxy_world_witness'])=={'L','R'} and not br['connected_skin_neutral']['native_pose_motion_verified'] and not br['artist_acceptance'],'Actual neutral connected Blink receipt invalid')
 for name,reason in [('wrong_seam','Connected neck_join must exactly match actual interior Head-Neck material seam'),('dq','Ordinary unmasked vertex LBS'),('posed_rig','Resolve nonordinary rigid deform bone|Actual neutral posed bone matrix')]:
  p,pin,v,vsha=capture(name);out=root/(name+'-retopo-rejected.json')
  run(blender,ART/'fate_face_retopology_workbench.py',audit_args(p,pin,v,vsha,out),root/(name+'-retopo-rejected.log'),reason);need(not out.exists(),'Rejected connected source produced receipt');neg.append(name)
 # Actual independently saved constrained collision proxy: valid final skin
 # and retopo still pass, but the Blink reviewer must refuse stale BVH scope.
 p,pin,v,vsha=capture('constrained_proxy');rtp=root/'constrained-proxy-retopo.json'
 run(blender,ART/'fate_face_retopology_workbench.py',audit_args(p,pin,v,vsha,rtp),root/'constrained-proxy-retopo.log')
 rejected=root/'constrained-proxy-blink-rejected.json'
 run(blender,ART/'fate_artist_eyelid_review.py',blink_args(p,pin,rtp,sha(rtp),v,vsha,rejected),root/'constrained-proxy-blink.log','Connected Blink requires independent static eye collision proxy')
 need(not rejected.exists(),'Actual constrained proxy received Blink receipt');neg.append('constrained_proxy')
 stale=root/'stale-connected-rejected.json';p=root/'wrong_seam.blend'
 run(blender,ART/'fate_face_retopology_workbench.py',audit_args(p,sha(p),w,ws,stale),root/'stale-connected.log','Actual exact connected saved source witness required');need(not stale.exists(),'Stale source accepted');neg.append('stale_connected_source')
 # Old head patch path must still refuse the final rigged source rather than
 # silently opt in; old fixture itself passed unchanged earlier.
 denied=root/'legacy-profile-rejected.json'
 run(blender,ART/'fate_face_retopology_workbench.py',['audit','SyntheticConnectedEyelids',denied],root/'legacy-profile.log','Apply/review modifiers',prefile=src);need(not denied.exists(),'Legacy profile silently admitted connected rig');neg.append('legacy_requires_explicit_profile')
 # Final connected retopo witness linked to actual source cannot be used
 # with changed/mismatched review bytes; preserve source across all tests.
 stale_rt=root/'stale-retopo.json';stale_rt.write_text(retopo.read_text().replace('"actual_head_neck_seam_edges": '+str(rt['connected_skin_neutral']['actual_head_neck_seam_edges']),'"actual_head_neck_seam_edges": 1'))
 need(sha(stale_rt)!=sha(retopo),'Actual stale witness negative unchanged')
 denied=root/'stale-retopo-rejected.json';run(blender,ART/'fate_artist_eyelid_review.py',blink_args(src,bs,stale_rt,sha(stale_rt),w,ws,denied),root/'stale-retopo.log','Current source retopology witness mismatch');need(not denied.exists(),'Stale retopo witness accepted');neg.append('stale_final_retopo')
 need(sha(old_source)==old_pin and sha(src)==bs and sha(mapping)==ms and sha(w)==ws,'Actual source changed during review')
 (root/'connected-test-receipt.json').write_text(json.dumps({'actual_source_sha256':bs,'actual_mapping_sha256':ms,'actual_connected_witness_sha256':ws,'actual_retopo_receipt_sha256':sha(retopo),'actual_blink_receipt_sha256':sha(blink),'independent_actual_neutral_lbs_samples':9,'negatives':neg,'legacy_head_fixture_actual_pass':True,'source_unchanged':True,'synthetic_not_art':True,'native_pose_motion_verified':False,'artist_acceptance':False},indent=2)+'\n')
def build(args):
 import bpy
 from mathutils import Vector
 sys.path.insert(0,str(ART));import fate_face_retopology_workbench as R
 source,source_sha,out=Path(args[0]),args[1],Path(args[2])
 need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack and sys.argv.count('--')==1 and source.resolve(strict=True)==source and sha(source)==source_sha,'Exact fresh synthetic source only')
 flags=sys.argv[1:sys.argv.index('--')];fixed=['--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python'];need(len(flags)==len(fixed)+1 and flags[:-1]==fixed and Path(flags[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),'Exact synthetic helper CLI required')
 need(out.is_dir() and not out.is_symlink() and out.resolve(strict=True)==out and all(not (out/f).exists()and not (out/f).is_symlink()for f in ('connected.blend','wrong_seam.blend','dq.blend','posed_rig.blend','constrained_proxy.blend','mapping.json')),'Fresh synthetic variants required')
 bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);need(Path(bpy.data.filepath).resolve()==source and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,'Exact loaded synthetic source required')
 need({o.name for o in bpy.context.scene.objects}=={'Synthetic explicit paired eyelids','Synthetic_EyeProxy_L','Synthetic_EyeProxy_R'} and not bpy.data.libraries and not bpy.data.images and not bpy.data.texts,'Exact old synthetic fixture objects only, no external/private data')
 old=bpy.data.objects['Synthetic explicit paired eyelids'];w=R.audit(old);m=old.data;m.calc_loop_triangles()
 verts=[tuple(v.co)for v in m.vertices];count=len(verts);faces=[tuple(t.vertices)for t in m.loop_triangles];roles=['head']*len(faces);neck=w['explicit_cycles']['neck_join']['ordered_local_vertex_rows']
 # Keep exact existing synthetic head/eye topology and shape rows. Attach
 # two real simple support rings to the actual previously open outer edge
 # and cap synthetic rear shell. No human geometry or new face generation.
 old_edges={}
 for t in faces:
  for a,b in zip(t,t[1:]+t[:1]):old_edges.setdefault(R.edge(a,b),[]).append((a,b))
 e=R.edge(neck[0],neck[1]);need(len(old_edges[e])==1,'Actual old neck edge not open');same=old_edges[e][0]==(neck[0],neck[1])
 rings=[neck]
 for y in (.025,.05):
  ids=[]
  for i in neck:ids.append(len(verts));v=verts[i];verts.append((v[0],y,v[2]))
  rings.append(ids)
 for k,(a,b)in enumerate(zip(rings,rings[1:])):
  for i in range(len(a)):
   j=(i+1)%len(a);tri=[(a[j],a[i],b[i]),(a[j],b[i],b[j])] if same else [(a[i],a[j],b[j]),(a[i],b[j],b[i])]
   faces+=tri;roles+=['neck' if k==0 else 'body']*2
 r=rings[-1];center=len(verts);verts.append((sum(verts[i][0]for i in r)/len(r),.05,sum(verts[i][2]for i in r)/len(r)))
 for i in range(len(r)):
  j=(i+1)%len(r);faces.append((r[j],r[i],center)if same else(r[i],r[j],center));roles.append('body')
 mesh=bpy.data.meshes.new('SyntheticConnectedEyelidMesh');mesh.from_pydata(verts,[],faces);mesh.update();obj=bpy.data.objects.new('SyntheticConnectedEyelids',mesh);bpy.context.collection.objects.link(obj)
 named={r:{'node':'Fate_ConnectedTest_'+r,'material':'Fate_ConnectedTest_'+r+'_Skin'}for r in ('head','neck','body')}
 for role,p in named.items():mesh.materials.append(bpy.data.materials.new(p['material']))
 uv=mesh.uv_layers.new(name='SyntheticSkinUV');uv.active_render=True
 for p,r in zip(mesh.polygons,roles):
  p.material_index=list(named).index(r);p.use_smooth=True
  for li,x in zip(p.loop_indices,((.1,.1),(.8,.1),(.1,.8)),strict=True):uv.data[li].uv=x
 # Exact actual original synthetic semantic labels survive on same head
 # vertex/edge identities; explicitly mark now interior head/neck loop.
 for a in m.attributes:
  if a.data_type!='INT' or not a.name.startswith(('FATE_RETOPO_','FATE_BLINK_PAIR_')):continue
  dst=mesh.attributes.new(a.name,'INT',a.domain)
  if a.domain=='POINT':
   for i in range(count):dst.data[i].value=a.data[i].value
  elif a.domain=='EDGE':
   values={R.edge(*e.vertices):x.value for e,x in zip(m.edges,a.data)}
   for e,x in zip(mesh.edges,dst.data):x.value=values.get(R.edge(*e.vertices),0)
 base=obj.shape_key_add(name='Basis',from_mix=False);blink=obj.shape_key_add(name='Artist_Blink',from_mix=False)
 for i in range(count):blink.data[i].co=m.shape_keys.key_blocks['Artist_Blink'].data[i].co
 arm=bpy.data.armatures.new('SyntheticConnectedEyelidRigData');rig=bpy.data.objects.new('SyntheticConnectedEyelidRig',arm);bpy.context.collection.objects.link(rig)
 bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig;bpy.ops.object.mode_set(mode='EDIT')
 a=arm.edit_bones.new('Root');a.head=(0,0,0);a.tail=(0,0,.1);b=arm.edit_bones.new('Child');b.head=(0,0,.1);b.tail=(0,0,.2);b.parent=a;bpy.ops.object.mode_set(mode='OBJECT')
 obj.parent=rig;grp=obj.vertex_groups.new(name='Root');grp.add(list(range(len(verts))),1.,'REPLACE');mod=obj.modifiers.new('OrdinaryNeutralLBS','ARMATURE');mod.object=rig
 bpy.data.objects.remove(old,do_unlink=True);bpy.context.view_layer.update()
 # Retain explicit actual collision proxies from old synthetic fixture.
 mapping={'schema':1,'source_object':obj.name,'rig_object':rig.name,'uv_layer':'SyntheticSkinUV','roles':named,'apertures':{k:{'topology':'open' if k.startswith('eye_')else'closed','reason':'Synthetic explicit source aperture decision, not art'}for k in ('eye_aperture_L','eye_aperture_R','mouth_aperture')}}
 (out/'mapping.json').write_text(json.dumps(mapping,sort_keys=True)+'\n')
 bpy.ops.wm.save_as_mainfile(filepath=str(out/'connected.blend'),compress=True)
 pin=sha(out/'connected.blend')
 attr=mesh.attributes[R.PREFIX+'neck_join'];saved=[v.value for v in attr.data];bad={R.edge(a,b)for a,b in zip(rings[1],rings[1][1:]+rings[1][:1])}
 for e,v in zip(mesh.edges,attr.data):v.value=int(R.edge(*e.vertices)in bad)
 bpy.ops.wm.save_as_mainfile(filepath=str(out/'wrong_seam.blend'),compress=True)
 for v,x in zip(attr.data,saved):v.value=x
 mod.use_deform_preserve_volume=True;bpy.ops.wm.save_as_mainfile(filepath=str(out/'dq.blend'),compress=True);mod.use_deform_preserve_volume=False
 rig.pose.bones['Root'].rotation_mode='XYZ';rig.pose.bones['Root'].rotation_euler[0]=.1;bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(out/'posed_rig.blend'),compress=True)
 rig.pose.bones['Root'].rotation_euler[0]=0.;bpy.context.view_layer.update();proxy=bpy.data.objects['Synthetic_EyeProxy_L'];constraint=proxy.constraints.new('COPY_LOCATION');constraint.target=rig;need(constraint.target==rig and len(proxy.constraints)==1,'Actual constrained proxy variant required');bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(out/'constrained_proxy.blend'),compress=True)
 need(sha(source)==source_sha and sha(out/'connected.blend')==pin,'Actual synthetic inputs unexpectedly changed')
def main():
 if '--' in sys.argv:
  a=sys.argv[sys.argv.index('--')+1:];need(a[0]=='build' and len(a)==4,'Synthetic fixture helper only');build(a[1:]);return
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--blender',required=True,type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args();stage(a.blender.resolve(strict=True),a.output.absolute())
if __name__=='__main__':main()
