#!/usr/bin/env python3
'''Signed derivative from exact reviewed Shino, changes only the skirt's
exclusive position indices; preserves mesh topology, skin weights, normals,
UV, morphs, camera-face contract and all original assets. Offset radial in
bind space, independent of runtime physics corrections or body collision.''' 
from pathlib import Path
import argparse,copy,hashlib,json,struct
import numpy as np
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('project',type=Path)
parser.add_argument('--millimetres',type=int,choices=(4,8,12),required=True)
args=parser.parse_args()
orig=args.project.resolve(strict=True);p=orig.parent;source_project_bytes=orig.read_bytes();project=json.loads(source_project_bytes);mf=p/project['character']['asset_manifest'];m=json.loads(mf.read_text());src=mf.parent/m['runtime']['entry'];blob=src.read_bytes();sha=lambda b:hashlib.sha256(b).hexdigest()
assert sha(blob)==m['runtime']['sha256']=='6f26965a5d4b68054001cbb99991dca91d995f68d2970bbe9b9639e7e7e62ff6' and m['license']['id']=='CC0-1.0'
magic,version,total,jlen,jtype=struct.unpack_from('<4sIII4s',blob);assert (magic,version,total,jtype)==(b'glTF',2,len(blob),b'JSON');blen,btype=struct.unpack_from('<I4s',blob,20+jlen);assert btype==b'BIN\0' and len(blob)==28+jlen+blen
doc=json.loads(blob[20:20+jlen]);old=blob[28+jlen:];names=[x['name'] for x in doc['materials']];prims=[pr for m0 in doc['meshes'] for pr in m0['primitives']];target,=[pr for pr in prims if names[pr['material']]=='F00_001_01_Bottoms_01_CLOTH'];pa=target['attributes']['POSITION'];assert not target.get('targets')
def accessor_bytes(ai,typ,components):
 a=doc['accessors'][ai];v=doc['bufferViews'][a['bufferView']];assert v['buffer']==0 and 'byteStride' not in v and 'sparse' not in a;off=v.get('byteOffset',0)+a.get('byteOffset',0);return np.frombuffer(old,dtype=typ,count=a['count']*components,offset=off).reshape(-1,components),off
positions,off=accessor_bytes(pa,'<f4',3);idx=np.unique(accessor_bytes(target['indices'],'<u4',1)[0]);assert len(idx)==742
for pr in prims:
 if pr is target or pr['attributes']['POSITION']!=pa:continue
 assert not np.intersect1d(idx,accessor_bytes(pr['indices'],'<u4',1)[0]).size
hips,=[n for n in doc['nodes'] if n.get('name')=='J_Bip_C_Hips'];center=np.array(hips['translation'])[[0,2]];assert abs(center[0]-.00030914)<1e-6
for mm in (args.millimetres,):
 assert mm in (4,8,12)
 d=copy.deepcopy(doc);pos=positions.copy();q=positions[idx].astype(float);radial=q[:,[0,2]]-center;norm=np.linalg.norm(radial,axis=1);assert np.all(norm>1e-5)
 # Smoothly grow only at the actual waist; source-bound top vertices receive
 # the full offset and skirt pleat below 1.005m is exactly unchanged.
 t=np.clip((q[:,1]-1.005)/.04,0,1);w=t*t*(3-2*t)*mm/1000.;offset=radial/norm[:,None]*w[:,None]
 pos[np.ix_(idx,[0,2])]=(q[:,[0,2]]+offset).astype(np.float32)
 changed=np.flatnonzero(np.any(pos!=positions,axis=1));assert set(changed)<=set(idx) and len(changed)>0;assert np.array_equal(pos[:,1],positions[:,1]);actual=np.linalg.norm(pos-positions,axis=1);assert max(actual)<(mm/1000.+1e-7)
 raw=bytearray(old);raw[off:off+pos.nbytes]=pos.tobytes();assert raw[:off]==old[:off] and raw[off+pos.nbytes:]==old[off+pos.nbytes:]
 a=d['accessors'][pa];a['min']=pos.min(axis=0).tolist();a['max']=pos.max(axis=0).tolist();j=json.dumps(d,separators=(',',':'),ensure_ascii=False).encode();j+=b' '*(-len(j)%4);new=struct.pack('<4sIII4s',b'glTF',2,28+len(j)+len(raw),len(j),b'JSON')+j+struct.pack('<I4s',len(raw),b'BIN\0')+raw;digest=sha(new)
 a=copy.deepcopy(m);adir=p/f'character-waist-fit-{digest}';out=p/f'{orig.stem}-waist-fit{mm}.project.json';receipt=p/f'{orig.stem}-waist-fit{mm}.receipt.json';
 if adir.exists() or out.exists() or receipt.exists():raise FileExistsError('Preserve previous authoring candidates')
 adir.mkdir();path=adir/'waist-fit.vrm';path.write_bytes(new);a['runtime'].update(entry=path.name,sha256=digest);a['asset']['id']='fate.character.derived.waistfit.'+digest;a['asset']['name']+=' (waist fit candidate)';a['provenance']['author']+='; Fate Engine (skirt waist fit candidate)';a['provenance']['source']+='; native/tools/author_shino_waist_fit.py';a['camera_morph_guard']['asset_sha256']=digest;manifest=adir/'character.asset.json';manifest.write_text(json.dumps(a,indent=2)+'\n')
 c=copy.deepcopy(project);c['character']['asset_manifest']=manifest.relative_to(p).as_posix();out.write_text(json.dumps(c,indent=2)+'\n');r={'source_sha256':sha(blob),'derived_sha256':digest,'changed_skirt_vertices':len(changed),'max_displacement_m':float(max(actual)),'original_non_skirt_positions_exact':True,'body_skin_normals_uv_weights_morphs_unchanged':True,'rest_geometry_offset_only':True,'camera_morph_guard_slots_unchanged':True,'artistic_acceptance':False};receipt.write_text(json.dumps(r,indent=2)+'\n');assert orig.read_bytes()==source_project_bytes and src.read_bytes()==blob;print(mm,r)
