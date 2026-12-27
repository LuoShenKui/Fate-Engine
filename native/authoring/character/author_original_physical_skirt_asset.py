"""Prepare a neutral physical-fit proof asset from our own B08 GLB.
Preserve all source vertices, normals, weights, UVs and triangles; combine
body/skirt accessor streams as required by existing native Jolt contract.
Strip dormant body girth targets only in this *separate* candidate; not an
accepted replacement for the 8-control Creator or a final physical refit.
"""
from pathlib import Path
import json,struct,sys,hashlib
src,out=map(Path,sys.argv[1:]);out.mkdir(parents=True,exist_ok=True);raw=src.read_bytes()
n=struct.unpack_from('<I',raw,12)[0];g=json.loads(raw[20:20+n]);length,tag=struct.unpack_from('<II',raw,20+n);assert tag==0x004e4942
buf=bytearray(raw[28+n:28+n+length])
def accessor_bytes(i):
 a=g['accessors'][i];v=g['bufferViews'][a['bufferView']];width={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]*{5121:1,5123:2,5125:4,5126:4}[a['componentType']]
 assert not a.get('sparse') and v.get('buffer',0)==0
 stride=v.get('byteStride',width);off=v.get('byteOffset',0)+a.get('byteOffset',0)
 return b''.join(buf[off+j*stride:off+j*stride+width] for j in range(a['count']))
def add(data,ctype,kind,count,target,minimum=None,maximum=None):
 while len(buf)%4:buf.append(0)
 off=len(buf);buf.extend(data);view=len(g['bufferViews']);g['bufferViews'].append({'buffer':0,'byteOffset':off,'byteLength':len(data),'target':target})
 i=len(g['accessors']);a={'bufferView':view,'componentType':ctype,'count':count,'type':kind}
 if minimum is not None:a['min']=minimum;a['max']=maximum
 g['accessors'].append(a);return i
def find(name):return next(m for m in g['meshes'] if m.get('name')==name)
body=find('Fate_BaseBody_v01');skirt=find('Fate_Original_Pleated_Skirt');vest=find('Fate_Original_Tailored_Vest')
for m in (body,skirt,vest):
 m.pop('weights',None);m.pop('extras',None)
 for p in m['primitives']:p.pop('targets',None)
a,b=body['primitives'][0],skirt['primitives'][0]
assert set(a['attributes'])==set(b['attributes'])=={'POSITION','NORMAL','TEXCOORD_0','JOINTS_0','WEIGHTS_0'}
count_a=g['accessors'][a['attributes']['POSITION']]['count'];count_b=g['accessors'][b['attributes']['POSITION']]['count']
combined={}
for key,ai in a['attributes'].items():
 bi=b['attributes'][key];x,y=g['accessors'][ai],g['accessors'][bi];assert (x['componentType'],x['type'])==(y['componentType'],y['type'])
 lo=hi=None
 if key=='POSITION':
  lo=[min(c,d) for c,d in zip(x['min'],y['min'])];hi=[max(c,d) for c,d in zip(x['max'],y['max'])]
 combined[key]=add(accessor_bytes(ai)+accessor_bytes(bi),x['componentType'],x['type'],count_a+count_b,34962,lo,hi)
a['attributes']=combined;b['attributes']=combined.copy()
ix=b['indices'];x=g['accessors'][ix];assert x['componentType']==5123 and count_a+count_b<65536
indices=struct.unpack('<'+'H'*x['count'],accessor_bytes(ix));b['indices']=add(struct.pack('<'+'H'*len(indices),*[i+count_a for i in indices]),5123,'SCALAR',len(indices),34963)
mat=g['materials'][a['material']];mat['alphaMode']='MASK';mat['alphaCutoff']=.5
# The original body image is opaque. No body triangles/texels hidden.
g['buffers'][0]['byteLength']=len(buf)
j=json.dumps(g,separators=(',',':')).encode();j+=b' '*((-len(j))%4)
buf.extend(b'\0'*((-len(buf))%4))
path=out/'fate-original-body-v01.glb';path.write_bytes(struct.pack('<4sII',b'glTF',2,12+8+len(j)+8+len(buf))+struct.pack('<II',len(j),0x4e4f534a)+j+struct.pack('<II',len(buf),0x004e4942)+buf)
print('Shared original physical stream',count_a,count_b,'same original vertices and exact remapped triangles',hashlib.sha256(path.read_bytes()).hexdigest())
