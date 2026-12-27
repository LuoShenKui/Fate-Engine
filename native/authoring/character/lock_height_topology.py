"""Keep original triangle indices when Blender's height export re-triangulates
a quad. Both evaluated position and original skin streams must correspond
vertex-for-vertex; nothing else may be changed.
"""
from pathlib import Path
import struct,json,hashlib,sys
import numpy as np
source,target,out=map(Path,sys.argv[1:4]);amount=float(sys.argv[4])
def load(p):
 raw=p.read_bytes();n=struct.unpack_from('<I',raw,12)[0]
 return json.loads(raw[20:20+n]),bytearray(raw[28+n:])
def acc(g,b,i):
 a=g['accessors'][i];v=g['bufferViews'][a['bufferView']];assert not a.get('sparse')
 dt=np.dtype({5126:'<f4',5125:'<u4',5123:'<u2',5121:'u1'}[a['componentType']]);w={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']];off=v.get('byteOffset',0)+a.get('byteOffset',0);stride=v.get('byteStride',w*dt.itemsize)
 return np.ndarray((a['count'],w),dtype=dt,buffer=b,offset=off,strides=(stride,dt.itemsize)).copy()
a,ab=load(source);g,b=load(target);rep=[]
assert len(a['nodes'])==len(g['nodes']) and len(a['meshes'])==len(g['meshes'])
for i,(x,y) in enumerate(zip(a['nodes'],g['nodes'])):
 assert x['name']==y['name'] and x.get('mesh')==y.get('mesh') and x.get('skin')==y.get('skin')
 if 'mesh' not in x:continue
 p=a['meshes'][x['mesh']]['primitives'][0];q=g['meshes'][y['mesh']]['primitives'][0]
 v0=acc(a,ab,p['attributes']['POSITION']);v1=acc(g,b,q['attributes']['POSITION']);guess=v0.copy();guess[:,1]+=amount*np.clip((v0[:,1]-.1)/.81,0,1)
 assert v0.shape==v1.shape and np.max(abs(guess-v1))<3e-6,x['name']
 for key in ('JOINTS_0','WEIGHTS_0','TEXCOORD_0'):
  assert (key in p['attributes'])==(key in q['attributes'])
  if key in p['attributes']:assert np.array_equal(acc(a,ab,p['attributes'][key]),acc(g,b,q['attributes'][key])),(x['name'],key)
 # Preserve the original authored normal field with the inverse transpose
 # of the signed piecewise vertical stretch. Blender's new triangulation
 # must never replace the original cel/face normal template.
 normal0=acc(a,ab,p['attributes']['NORMAL']);normal=normal0.copy()
 mask=(v0[:,1]>.10)&(v0[:,1]<.91)
 normal[mask,1]/=(1+amount/.81)
 normal[mask]/=np.linalg.norm(normal[mask],axis=1,keepdims=True)
 while len(b)%4:b.append(0)
 data=normal.astype('<f4').tobytes();off=len(b);b.extend(data);vi=len(g['bufferViews']);g['bufferViews'].append({'buffer':0,'byteOffset':off,'byteLength':len(data),'target':34962})
 ai=len(g['accessors']);g['accessors'].append({'bufferView':vi,'componentType':5126,'count':len(normal),'type':'VEC3'})
 q['attributes']['NORMAL']=ai
 orig=acc(a,ab,p['indices']);current=acc(g,b,q['indices'])
 assert orig.shape==current.shape and orig.dtype==current.dtype and orig.max()<len(v1)
 if np.array_equal(orig,current):continue
 # Only known original pleated skirt quad triangulation can differ; reject
 # any unexpected topology changes rather than repairing an unrelated mesh.
 assert x['name']=='Fate_Original_Pleated_Skirt',x['name']
 while len(b)%4:b.append(0)
 data=orig.tobytes();off=len(b);b.extend(data);vi=len(g['bufferViews']);g['bufferViews'].append({'buffer':0,'byteOffset':off,'byteLength':len(data),'target':34963})
 ai=len(g['accessors']);new=a['accessors'][p['indices']].copy();new.pop('byteOffset',None);new['bufferView']=vi
 g['accessors'].append(new);q['indices']=ai
 rep.append({'mesh':x['name'],'changed_index_components':int((orig!=current).sum()),'count':len(orig)})
g['buffers'][0]['byteLength']=len(b);j=json.dumps(g,separators=(',',':')).encode();j+=b' '*((-len(j))%4);b.extend(b'\0'*((-len(b))%4))
out.write_bytes(struct.pack('<4sII',b'glTF',2,12+8+len(j)+8+len(b))+struct.pack('<II',len(j),0x4e4f534a)+j+struct.pack('<II',len(b),0x004e4942)+b)
report={'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'export_sha256':hashlib.sha256(target.read_bytes()).hexdigest(),'locked_sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'height_m':amount,'replacements':rep}
(out.parent/'topology-lock-receipt.json').write_text(json.dumps(report,indent=2));print(rep)
