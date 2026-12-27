"""Retain only authored rotations after certifying exported translations/scales are constant."""
import struct,json,sys,math
from pathlib import Path
src,dst=map(Path,sys.argv[1:]);raw=src.read_bytes();jslen=struct.unpack_from('<I',raw,12)[0];js=json.loads(raw[20:20+jslen]);bin_chunk=raw[20+jslen:];buf=memoryview(bin_chunk)[8:]
def vals(i):
 a=js['accessors'][i];v=js['bufferViews'][a['bufferView']];width={'SCALAR':1,'VEC3':3,'VEC4':4}[a['type']];assert a['componentType']==5126
 return [struct.unpack_from('<'+'f'*width,buf,v.get('byteOffset',0)+a.get('byteOffset',0)+k*v.get('byteStride',width*4)) for k in range(a['count'])]
for a in js['animations']:
 kept=[];samplers=[]
 for ch in a['channels']:
  s=a['samplers'][ch['sampler']];path=ch['target']['path'];samples=vals(s['output'])
  if path!='rotation':
   assert path in ('translation','scale')
   node=js['nodes'][ch['target']['node']];ref=node.get(path,[0,0,0] if path=='translation' else [1,1,1]);assert max(abs(x-y) for sample in samples for x,y in zip(sample,ref))<1e-5,(node.get('name'),path,ref,samples[0])
   continue
  assert s.get('interpolation','LINEAR')=='LINEAR'
  ref=js['nodes'][ch['target']['node']].get('rotation',[0,0,0,1])
  if max(abs(abs(sum(x*y for x,y in zip(sample,ref)))-1) for sample in samples)<1e-6:continue
  kept.append({**ch,'sampler':len(samplers)});samplers.append(s)
 a['channels']=kept;a['samplers']=samplers
 print(a['name'],len(kept),'authored rotation channels preserved; excluded only rest-equivalent constant tracks')
data=json.dumps(js,separators=(',',':')).encode();data+=b' '*((-len(data))%4)
dst.write_bytes(struct.pack('<4sII',b'glTF',2,12+8+len(data)+len(bin_chunk))+struct.pack('<I4s',len(data),b'JSON')+data+bin_chunk)
