"""Resign one forbidden geometry mutation in a copied signed body catalog.

A correct hash is necessary but not sufficient: switching to a narrow body
must reject either a protected lower-body vertex or a change to the same face.
Do not modify the source fixture.
"""
import argparse,hashlib,json,shutil,struct
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('source',type=Path);p.add_argument('output',type=Path)
p.add_argument('mutation',choices=('body','face'))
a=p.parse_args()
source=a.source.resolve();out=a.output.resolve();assert not out.exists()
shutil.copytree(source.parent,out,ignore=shutil.ignore_patterns('cooked-characters','.fate-cook-pending','*.fate-write'))
sha=lambda b:hashlib.sha256(b).hexdigest()
def write(path,data):
 b=(json.dumps(data,indent=2)+'\n').encode();path.write_bytes(b);return sha(b)
project=out/source.name;doc=json.loads(project.read_text())
catalog=out/doc['editor_original_base_families']['path'];families=json.loads(catalog.read_text())
family=next(x for x in families['families'] if x['id']=='classic-narrow')
hair=out/family['hair_catalog']['path'];variants=json.loads(hair.read_text())
entry=next(x for x in variants['variants'] if x['id']=='bob')
manifest=out/entry['asset_manifest'];m=json.loads(manifest.read_text())
glb=manifest.parent/m['runtime']['entry'];raw=bytearray(glb.read_bytes());assert sha(raw)==m['runtime']['sha256']
n=struct.unpack_from('<I',raw,12)[0];model=json.loads(raw[20:20+n])
name='Fate_BaseBody_v01' if a.mutation=='body' else 'Fate_Head_Base_v01'
node=next(x for x in model['nodes'] if x.get('name')==name)
prim=model['meshes'][node['mesh']]['primitives'][0];acc=model['accessors'][prim['attributes']['POSITION']]
assert acc['componentType']==5126 and acc['type']=='VEC3' and 'sparse' not in acc
view=model['bufferViews'][acc['bufferView']]
start=28+n+acc.get('byteOffset',0)+view.get('byteOffset',0);stride=view.get('byteStride',12)
for i in range(acc['count']):
 x,y,z=struct.unpack_from('<3f',raw,start+i*stride)
 if (.2<y<.6 if a.mutation=='body' else 1.45<y<1.49):
  struct.pack_into('<f',raw,start+i*stride,x+.001)
  print(f'Resigned 1 mm unauthorized {a.mutation} mutation at vertex {i}, y={y:g}')
  break
else:raise RuntimeError('Protected test vertex unavailable')
glb.write_bytes(raw);m['runtime']['sha256']=sha(raw);write(manifest,m)
entry['asset_sha256']=m['runtime']['sha256'];family['hair_catalog']['sha256']=write(hair,variants)
doc['editor_original_base_families']['sha256']=write(catalog,families)
write(project,doc)
print(project)
