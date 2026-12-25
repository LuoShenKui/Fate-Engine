"""Independent posed geometry reconstruction using exact native published
joint matrices, expression groups, camera and actor transform. Reconstructs
the C++ skin/camera-morph math on signed positions. No image/RGBA alteration.
Not a GPU vertex-buffer readback nor shader corrective geometry."""
from pathlib import Path
import argparse,hashlib,json,struct,math,numpy as np
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--project",type=Path,required=True,help="Signed neutral control Project descriptor")
parser.add_argument("--neutral-log",type=Path,required=True,help="Native full published pose/camera/expression trace")
parser.add_argument("--candidate-log",type=Path,required=True)
parser.add_argument("--face-mesh",type=int,required=True,help="Explicit authored glTF face mesh index, no name heuristic")
parser.add_argument("--report",type=Path,required=True)
parser.add_argument("--require-camera",action="store_true")
parser.add_argument("--max-new-reversal-events",type=int,default=None)
args=parser.parse_args()
assert args.face_mesh>=0
root=args.project.resolve().parent
project=json.loads(args.project.read_text())
mp=root/project['character']['asset_manifest'];man=json.loads(mp.read_text());asset=(mp.parent/man['runtime']['entry']).read_bytes()
assert hashlib.sha256(asset).hexdigest()==man['runtime']['sha256']
n=struct.unpack_from('<I',asset,12)[0];g=json.loads(asset[20:20+n]);raw=asset[28+n:]
assert len(g['buffers'])==1
def acc(i):
 a=g['accessors'][i];b=g['bufferViews'][a['bufferView']]
 assert 'sparse' not in a and not a.get('normalized',False) and b['buffer']==0
 c={'SCALAR':1,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
 t=np.dtype({5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']])
 assert b.get('byteStride',t.itemsize*c)==t.itemsize*c
 z=np.frombuffer(raw,dtype=t,count=a['count']*c,offset=b.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,c)
 return z.astype(float) if t.kind=='f' else z.astype(np.int64)
def trace(f):
 ls=f.read_text().splitlines()
 assert ls[-1]=='Fate Native Room GPU bootstrap exited cleanly.'
 poses={};expression={};camera={};actor={}
 for l in ls:
  a=l.split(',');k=a[0]
  if k=='StreetSecondaryNode':
   f,i=int(a[1]),int(a[2]);pose=poses.setdefault(f,{});assert i not in pose and len(a)==19
   pose[i]=np.asarray(a[3:],float).reshape(4,4).T
  if k=='StreetExpression':
   f=int(a[1]);expression[f]={a[i]:float(a[i+1]) for i in range(3,len(a),2)}
  if k=='StreetCamera':camera[int(a[1])]=np.asarray(a[3:6],float)
  if k=='Sole':actor[int(a[1])]=(float(a[5]),np.asarray(a[6:9],float))
 assert len(poses)==len(expression)==len(camera)==len(actor)==168
 for i,pose in poses.items(): assert set(pose)==set(range(len(g['nodes'])))
 return poses,expression,camera,actor
base_trace=trace(args.neutral_log);test_trace=trace(args.candidate_log)
for i in (0,2,3):
 for f in range(168):
  if i==0:
   for j in base_trace[i][f]:assert np.array_equal(base_trace[i][f][j],test_trace[i][f][j])
  elif i==2:assert np.array_equal(base_trace[i][f],test_trace[i][f])
  else:assert base_trace[i][f][0]==test_trace[i][f][0] and np.array_equal(base_trace[i][f][1],test_trace[i][f][1])
groups={('custom:'+x['name']) if x.get('presetName')=='unknown' else x.get('presetName'):x for x in g['extensions']['VRM']['blendShapeMaster']['blendShapeGroups']}
matpath=root/project['character']['material_profile']['path'];mt=matpath.read_bytes()
assert hashlib.sha256(mt).hexdigest()==project['character']['material_profile']['sha256']
materials=json.loads(mt)['materials'];mesh=g['meshes'][args.face_mesh];names=mesh['extras']['targetNames']
assert 'VRM' in g['extensions']
node,=[n for n in g['nodes'] if n.get('mesh')==args.face_mesh];skin=g['skins'][node['skin']]
joint_ids=skin['joints'];ibm=acc(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
nodes={x['name']:i for i,x in enumerate(g['nodes'])}
def smooth(x):
 x=np.clip(x,0.,1.);return x*x*(3-2*x)
def support(d,rad,core):
 if core==0:return smooth(1-d/rad)
 if d<=core:return 1.
 return smooth(1-(d-core)/(rad-core))
def camera_term(b,pose,eye,actor):
 yaw,position=actor;s,c=math.sin(yaw),math.cos(yaw)
 model=np.array([[c,0,-s,position[0]],[0,1,0,position[1]],[s,0,c,position[2]],[0,0,0,1.]])
 head=model@pose[nodes[b['head']]];axes=head[:3,:3].copy();axes/=np.linalg.norm(axes,axis=0)
 ray=axes.T@(eye-head[:3,3]);ray[2]*=-1. # VRM0 faces -z.
 horiz=math.hypot(ray[0],ray[2])
 if horiz==0:return 0.
 y=math.degrees(math.atan2(ray[0],ray[2]));pitch=math.degrees(math.atan2(ray[1],horiz))
 yd=abs(math.remainder(y-b['yaw_degrees'],360.))
 return b['peak_weight']*support(yd,b['yaw_radius_degrees'],b.get('yaw_core_degrees',0.))*support(abs(pitch-b['pitch_degrees']),b['pitch_radius_degrees'],b.get('pitch_core_degrees',0.))*smooth((90-abs(pitch))/10)
def areas(pos,tri):
 t=pos[tri];return np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0])
details=[];counts={'without_camera':0,'with_camera':0};sampled=[];cam_nonzero=0
for i,a in enumerate(mesh['primitives']):
 mat=g['materials'][a['material']]['name'];attrs=a['attributes']
 base=acc(attrs['POSITION']);joint=acc(attrs['JOINTS_0']);w=acc(attrs['WEIGHTS_0']);w/=w.sum(axis=1,keepdims=True)
 assert joint.max()<len(joint_ids) and joint.shape==w.shape and np.all(w>=0)
 tri=acc(a['indices']).reshape(-1,3)
 delta={j:acc(t['POSITION']) for j,t in enumerate(a['targets'])}
 def expr(terms,camera):
  weights=np.zeros(len(delta))
  for name,value in terms.items():
   v1=groups[name];amt=(1. if value>=.5 else 0.) if v1.get('isBinary',False) else value
   for bind in v1['binds']:
    if bind['mesh']==args.face_mesh:
     t=bind['index'];weights[t]=min(1,weights[t]+amt*bind['weight']/100)
  for t,val in camera.items():weights[t]=min(1,weights[t]+val)
  pos=base.copy()
  for t,x in enumerate(weights):
   if x:pos+=x*delta[t]
  return pos
 for f in range(168):
  pose=base_trace[0][f];pal=np.asarray([pose[j] for j in joint_ids])@ibm
  T=np.einsum('nk,nkij->nij',w,pal[joint])
  def skinpos(x):return np.einsum('nij,nj->ni',T[:,:3,:3],x)+T[:,:3,3]
  ref=areas(skinpos(base),tri);den=np.sum(ref*ref,axis=1);valid=den>1e-24;den=np.where(valid,den,1.)
  nweights=base_trace[1][f];tweights=test_trace[1][f]
  assert abs(nweights.get('blink',0)-tweights.get('blink',0))<1e-7
  terms={names.index(b['target']):camera_term(b,pose,base_trace[2][f],base_trace[3][f]) for b in materials.get(mat,{}).get('camera_morphs',[])}
  if any(x>0 for x in terms.values()):cam_nonzero+=1
  for key,cm in [('without_camera',{}),('with_camera',terms)]:
   neutral=areas(skinpos(expr(nweights,cm)),tri);candidate=areas(skinpos(expr(tweights,cm)),tri)
   nr=np.sum(neutral*ref,axis=1)/den;cr=np.sum(candidate*ref,axis=1)/den
   rev=np.flatnonzero(valid&(nr>.05)&(cr<0))
   if len(rev):
    counts[key]+=len(rev);details.append({'frame':f,'primitive':i,'material':mat,'mode':key,'triangles':rev.tolist(),'blink':tweights.get('blink',0),'camera_terms':{names[t]:float(x) for t,x in cm.items()},'most_negative_ratio':float(cr[rev].min())})
receipt={'face_mesh':args.face_mesh,'neutral_log_sha':hashlib.sha256(args.neutral_log.read_bytes()).hexdigest(),'candidate_log_sha':hashlib.sha256(args.candidate_log.read_bytes()).hexdigest(),'asset_sha':man['runtime']['sha256'],'signed_material_sha':project['character']['material_profile']['sha256'],'native_published_pose_frames':168,'primitives':len(mesh['primitives']),'active_camera_primitive_frames':cam_nonzero,'triangle_frame_event_counts':counts,'new_reversals':details,'scope':'independent reconstructed skinned positions from exact native-published matrices and current camera morph inputs; no GPU vertex-buffer readback or shader corrective geometry'}
if args.require_camera:assert cam_nonzero>0
args.report.write_text(json.dumps(receipt,indent=2)+'\n');print(counts, 'active camera primitive frames:',cam_nonzero)
if args.max_new_reversal_events is not None:
 assert args.max_new_reversal_events>=0 and max(counts.values())<=args.max_new_reversal_events,counts
