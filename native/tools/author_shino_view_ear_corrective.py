#!/usr/bin/env python3
"""Append a bounded camera-dependent ear fit calibrated by original native posed-head ray.
Protect facial seams and non-ear vertices; no source binary/texture/skin alteration.
Observed native camera frame105 yaw=53.355°, pitch=25.960° with visible skin pinholes.
"""
import argparse,hashlib,json,struct
from pathlib import Path
import numpy as np
PIN="51a2432adc9ffd944e17a0e0f3e84e0e5f96e80f0e59e3ad01fd0d8ae47f73a5"
def sha(b):return hashlib.sha256(b).hexdigest()
def check(ok,msg):
 if not ok:raise ValueError(msg)
def encoded(x):return (json.dumps(x,ensure_ascii=False,indent=2)+'\n').encode()
def author(project,mm,lobe=False,lobe_down=False,lobe_up=False):
 check(not (lobe_down and lobe_up) and (not (lobe_down or lobe_up) or lobe),"Lobule direction requires the confirmed local envelope")
 root=project.parent;src=project.read_bytes();cfg=json.loads(src);c=cfg['character']
 mf=root/c['asset_manifest'];m0=mf.read_bytes();m=json.loads(m0);asset=mf.parent/m['runtime']['entry'];blob=asset.read_bytes()
 check(sha(blob)==PIN==m['runtime']['sha256'] and m['license']['id']=='CC0-1.0','Expected exact reviewed licensed source')
 prof=root/c['material_profile']['path'];p0=prof.read_bytes();check(sha(p0)==c['material_profile']['sha256'],'Unverified material profile')
 p=json.loads(p0);mat=p['materials']['F00_000_00_Face_00_SKIN'];existing=mat['camera_morphs'];check(len(existing)==2,'Expected prior two cheek correctives')
 _,_,_,j,_=struct.unpack_from('<4sIII4s',blob);d=json.loads(blob[20:20+j]);size,kind=struct.unpack_from('<I4s',blob,20+j);raw0=blob[28+j:];check(kind==b'BIN\0' and size==len(raw0) and len(d['buffers'])==1,'Expected single BIN')
 def read(i):
  a=d['accessors'][i];v=d['bufferViews'][a['bufferView']];check('sparse' not in a and v['buffer']==0,'Unsupported sparse/external')
  dt={5126:'<f4',5123:'<u2',5125:'<u4',5121:'u1'}[a['componentType']];n=np.dtype(dt).itemsize;cols={'SCALAR':1,'VEC3':3}[a['type']]
  return np.ndarray((a['count'],cols),dtype=dt,buffer=raw0,offset=v.get('byteOffset',0)+a.get('byteOffset',0),strides=(v.get('byteStride',cols*n),n))
 face,=[i for i,x in enumerate(d['materials']) if x.get('name')=='F00_000_00_Face_00_SKIN']
 mi,=[i for i,x in enumerate(d['meshes']) if any(y.get('material')==face for y in x['primitives'])];mesh=d['meshes'][mi];check(mesh['name']=='Face.baked','Unexpected mesh')
 ps=mesh['primitives'];pi,=set(q['attributes']['POSITION'] for q in ps);positions=read(pi);check(len(positions)==2339,'Unexpected mesh count')
 ear_candidates=[]
 for i,q in enumerate(ps):
  if q['material']!=face:continue
  ids=np.unique(read(q['indices']).ravel())
  if len(ids)==186 and positions[ids,1].min()>1.43 and positions[ids,1].max()<1.50 and abs(positions[ids,0]).max()>.108:ear_candidates.append((i,ids))
 check(len(ear_candidates)==1,'Unexpected ear primitive')
 k,ear=ear_candidates[0];other=set()
 for i,q in enumerate(ps):
  if i!=k:other.update(read(q['indices']).ravel().tolist())
 keys={tuple(np.round(positions[i],6)) for i in other}
 chosen=np.array([i for i in ear if i not in other and tuple(np.round(positions[i],6)) not in keys and positions[i,0]>(.070 if lobe else .080)],dtype=int)
 w=np.clip((positions[chosen,0]-.080309)/.028,0,1);w=w*w*(3-2*w);outer=w.copy();l=np.zeros_like(w)
 if lobe:
  # Real native frame105 projection identifies the second sliver on the lower
  # right ear lobule triangles 2214/2215/2216/2217; the earlier outer-only
  # taper missed their x=.082–.088 support. Preserve the face seam.
  def smooth(lo,hi,v):
   t=np.clip((v-lo)/(hi-lo),0,1);return t*t*(3-2*t)
  x,y,z=positions[chosen].T
  l=smooth(.070,.080,x)*(1-smooth(.092,.101,x))*smooth(1.430,1.436,y)*(1-smooth(1.449,1.458,y))*smooth(-.001,.007,z)*(1-smooth(.021,.031,z))
  w=np.maximum(w,l)
  check(all(i in chosen for i in (2214,2215,2216,2217,2242,2243,2245)),"Projected lobule is not safe ear-only support")
 # Direction away from actual eye ray, projected onto horizontal head plane.
 # Preserve vertical ear shape. Opposite ear and all seams are untouched.
 direction=np.array([-.331078559,0.,.246283546]);direction/=np.linalg.norm(direction)
 delta=np.zeros((len(positions),3),np.float32)
 if lobe_down or lobe_up:
  # Actual remaining artifact is the lower lobule's projected coverage of a
  # hair alpha gap, not the outer ear. Move its localized support downward
  # away from that gap, blended into the already verified outer tuck.
  local=np.array([-.35,.85 if lobe_up else -.85,.20]);local/=np.linalg.norm(local)
  blend=(l/(l+outer+1e-8))[:,None]
  rays=(1.-blend)*direction[None,:]+blend*local[None,:]
  rays/=np.linalg.norm(rays,axis=1)[:,None]
  delta[chosen]=w[:,None]*rays*mm*.001
 else:delta[chosen]=w[:,None]*direction[None,:]*mm*.001
 active=np.flatnonzero(np.any(delta!=0,axis=1));check(len(active)>30 and not any(i in other for i in active),'Unsafe ear support')
 peak=float(np.linalg.norm(delta,axis=1).max()*1000);check(peak<=mm+.001,'Displacement exceeds review bound')
 raw=bytearray(raw0)
 def append(v):
  raw.extend(b'\0'*(-len(raw)%4));start=len(raw);b=v.astype('<f4').tobytes();raw.extend(b)
  vi=len(d['bufferViews']);d['bufferViews'].append(dict(buffer=0,byteOffset=start,byteLength=len(b)))
  ai=len(d['accessors']);d['accessors'].append(dict(bufferView=vi,componentType=5126,count=len(v),type='VEC3',min=v.min(0).tolist(),max=v.max(0).tolist()))
  return ai
 di=append(delta);zero=append(np.zeros_like(delta));count,=set(len(q['targets']) for q in ps);names=mesh['extras']['targetNames'];check(len(names)==count,'Morph names mismatch')
 target='NPR review - right ear occlusion fit';check(target not in names,'Duplicate corrective');names.append(target)
 if 'weights' in mesh:mesh['weights'].append(0)
 for q in ps:q['targets'].append({'POSITION':di if q['material']==face else zero})
 for node in d['nodes']:
  if node.get('mesh')==mi and 'weights' in node:node['weights'].append(0)
 binding=dict(target=target,head='J_Bip_C_Head',yaw_degrees=53.355,pitch_degrees=25.960,yaw_radius_degrees=24,pitch_radius_degrees=35,peak_weight=1)
 existing.append(binding)
 d['buffers'][0]['byteLength']=len(raw);enc=json.dumps(d,separators=(',',':'),ensure_ascii=False).encode();enc+=b' '*(-len(enc)%4)
 new=struct.pack('<4sIII4s',b'glTF',2,28+len(enc)+len(raw),len(enc),b'JSON')+enc+struct.pack('<I4s',len(raw),b'BIN\0')+raw
 check(raw[:len(raw0)]==raw0,'Original bytes changed')
 label=f'view-ear-{"lobe-up-" if lobe_up else "lobe-down-" if lobe_down else "lobe-" if lobe else ""}{mm:g}mm';a=asset.parent/f'{label}.vrm';am=mf.parent/f'{label}.asset.json';pm=prof.parent/f'{label}.material.json';pd=root/f'{label}.project.json'
 m['runtime'].update(entry=a.name,sha256=sha(new));m['provenance']['author']+='; Fate Engine camera-local ear fit candidate';m['provenance']['source']+='; native/tools/author_shino_view_ear_corrective.py'
 pb=encoded(p);c['asset_manifest']=am.relative_to(root).as_posix();c['material_profile']={'path':pm.relative_to(root).as_posix(),'sha256':sha(pb)}
 receipt=dict(original_sha256=PIN,candidate_sha256=sha(new),active_ear_vertices=len(active),max_displacement_mm=peak,original_BIN_bytes=len(raw0),binding=binding,projected_lobule_envelope=lobe,local_downward=lobe_down,local_upward=lobe_up,protected_vertices=len(other),artistic_accepted=False)
 files=[(a,new),(am,encoded(m)),(pm,pb),(pd,encoded(cfg)),(root/f'{label}.receipt.json',encoded(receipt))]
 check(not any(q.exists() for q,b in files),'Refusing to overwrite earlier candidate')
 for q,b in files:
  with q.open('xb') as f:f.write(b)
 check(project.read_bytes()==src and mf.read_bytes()==m0 and prof.read_bytes()==p0 and asset.read_bytes()==blob,'Original mutated')
 print(receipt)
if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('project',type=Path);a.add_argument('--mm',type=float,choices=[7.,9.],required=True);a.add_argument('--lobe',action='store_true');a.add_argument('--lobe-down',action='store_true');a.add_argument('--lobe-up',action='store_true');v=a.parse_args();author(v.project,v.mm,v.lobe,v.lobe_down,v.lobe_up)
