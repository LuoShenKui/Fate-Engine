"""Cook an original Fate character from a trusted native loader snapshot.
Never extrapolate morphs: use the actual editor/loader's output, preserve the
source rig, topology, images and skin weights, and remove static identity
targets from a distinct gameplay copy. The editable authoring GLB is untouched.
"""
from pathlib import Path
import hashlib,json,struct,sys
import numpy as np

def sha(b):return hashlib.sha256(b).hexdigest()
src,snapshot,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True)
raw=src.read_bytes();proof=json.loads(snapshot.read_text())
assert sha(raw)==proof['asset_sha256'] and proof['identity_sha256']
n=struct.unpack_from('<I',raw,12)[0];g=json.loads(raw[20:20+n]);length,tag=struct.unpack_from('<II',raw,20+n);assert tag==0x004e4942
buf=bytearray(raw[28+n:28+n+length])
widths={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
dtypes={5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}
def read(i):
 a=g['accessors'][i];v=g['bufferViews'][a['bufferView']]
 assert not a.get('sparse') and v.get('buffer',0)==0
 dt=np.dtype(dtypes[a['componentType']]);w=widths[a['type']]*dt.itemsize
 stride=v.get('byteStride',w);off=v.get('byteOffset',0)+a.get('byteOffset',0)
 return np.frombuffer(b''.join(buf[off+j*stride:off+j*stride+w] for j in range(a['count'])),dtype=dt).reshape(a['count'],widths[a['type']])
def add(arr,ctype,kind,target,bounds=False):
 arr=np.ascontiguousarray(arr,dtype=dtypes[ctype]);assert np.isfinite(arr).all()
 while len(buf)%4:buf.append(0)
 off=len(buf);data=arr.tobytes();buf.extend(data);view=len(g['bufferViews'])
 g['bufferViews'].append({'buffer':0,'byteOffset':off,'byteLength':len(data),'target':target})
 i=len(g['accessors']);a={'bufferView':view,'componentType':ctype,'count':len(arr),'type':kind}
 if bounds:a.update(min=arr.min(axis=0).tolist(),max=arr.max(axis=0).tolist())
 g['accessors'].append(a);return i
assert len(proof['primitives'])==len(g['meshes'])
for j,x in enumerate(proof['primitives']):
 assert x['mesh']==j
 m=g['meshes'][j];assert len(m['primitives'])==1
 p=m['primitives'][0];nodes=[v for v in g['nodes'] if v.get('mesh')==j]
 assert len(nodes)==1 and nodes[0]['name']==x['node'] and nodes[0]['skin']==x['skin']
 assert g['materials'][p['material']]['name']==x['material']
 assert np.array_equal(read(p['indices']).ravel(),x['indices'])
 at=p['attributes'];assert {'POSITION','NORMAL','JOINTS_0','WEIGHTS_0'}<=set(at)<= {'POSITION','NORMAL','TEXCOORD_0','JOINTS_0','WEIGHTS_0'}
 assert np.array_equal(read(at['JOINTS_0']),x['joints'])
 assert np.allclose(read(at['WEIGHTS_0']),x['weights'],rtol=0,atol=2e-7)
 for key,field,kind in [('POSITION','positions','VEC3'),('NORMAL','normals','VEC3'),('TEXCOORD_0','uv','VEC2')]:
  if key not in at:
   assert all(v is None for v in x[field]);continue
  val=np.array(x[field],dtype='<f4');assert val.shape==read(at[key]).shape and np.isfinite(val).all()
  at[key]=add(val,5126,kind,34962,key=='POSITION')
 # All current authoring morphs are static identity. Fail closed for expression/animation targets.
 if p.get('targets'):
  names=m.get('extras',{}).get('targetNames',[])
  assert len(names)==len(p['targets']) and all(k.startswith(('FATE_ID_','FATE_BODY_DRAFT_','FATE_EYE_DRAFT_')) for k in names)
  p.pop('targets');m.pop('weights',None);m['extras'].pop('targetNames')
  nodes[0].pop('weights',None)
assert not any(ch['target']['path']=='weights' for anim in g.get('animations',[]) for ch in anim['channels'])
def primitive(name):return next(m['primitives'][0] for m in g['meshes'] if m['name']==name)
a,b=primitive('Fate_BaseBody_v01'),primitive('Fate_Original_Pleated_Skirt')
count_a=len(read(a['attributes']['POSITION']));count_b=len(read(b['attributes']['POSITION']))
combined={}
for key,ai in a['attributes'].items():
 bi=b['attributes'][key];x,y=g['accessors'][ai],g['accessors'][bi];assert (x['componentType'],x['type'])==(y['componentType'],y['type'])
 combined[key]=add(np.concatenate((read(ai),read(bi))),x['componentType'],x['type'],34962,key=='POSITION')
a['attributes']=combined;b['attributes']=combined.copy()
ix=read(b['indices']).astype(np.uint32)+count_a
assert count_a+count_b<65536 and ix.max()<65536
b['indices']=add(ix,5123,'SCALAR',34963)
g['materials'][a['material']].update(alphaMode='MASK',alphaCutoff=.5)
g['buffers'][0]['byteLength']=len(buf)
j=json.dumps(g,separators=(',',':')).encode();j+=b' '*((-len(j))%4);buf.extend(b'\0'*((-len(buf))%4))
path=out/'fate-original-body-v01.glb'
path.write_bytes(struct.pack('<4sII',b'glTF',2,12+8+len(j)+8+len(buf))+struct.pack('<II',len(j),0x4e4f534a)+j+struct.pack('<II',len(buf),0x004e4942)+buf)
receipt={'source_asset_sha256':proof['asset_sha256'],'source_identity_sha256':proof['identity_sha256'],'source_material_sha256':proof['material_sha256'],'source_snapshot_sha256':sha(snapshot.read_bytes()),'cooked_asset_sha256':sha(path.read_bytes()),'shared_body_vertices':count_a,'shared_skirt_vertices':count_b,'primitive_count':len(proof['primitives'])}
(out/'identity-cook-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(receipt)
