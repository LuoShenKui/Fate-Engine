#!/usr/bin/env python3
"""Bounded reversible CC0 Shino ear-geometry fit, selected by real native skin-hole diagnosis.

The source model, ear primitive, protected seams and original binary data are pinned.
Only the ear-only external vertices receive a tapered inward displacement.
No alpha trick, hidden face plane, texture change or mesh replacement.
"""
import argparse,hashlib,json,struct
from pathlib import Path
import numpy as np
PIN="51a2432adc9ffd944e17a0e0f3e84e0e5f96e80f0e59e3ad01fd0d8ae47f73a5"

def sha(b):return hashlib.sha256(b).hexdigest()
def check(ok,msg):
    if not ok:raise ValueError(msg)
def encoded(x):return (json.dumps(x,ensure_ascii=False,indent=2)+'\n').encode()
def author(project,mm):
    root=project.parent;source=project.read_bytes();cfg=json.loads(source)
    mf=root/cfg['character']['asset_manifest'];manifest_raw=mf.read_bytes();manifest=json.loads(manifest_raw)
    source_asset=mf.parent/manifest['runtime']['entry'];blob=source_asset.read_bytes()
    check(sha(blob)==manifest['runtime']['sha256'] and manifest['license']['id']=='CC0-1.0',"Unverified or unlicensed source")
    check(sha(blob)==PIN,'Authoring envelope requires exact reviewed Shino revision')
    tag,v,n,j,kind=struct.unpack_from('<4sIII4s',blob)
    check((tag,v,n,kind)==(b'glTF',2,len(blob),b'JSON'),'Expected VRM GLB')
    d=json.loads(blob[20:20+j]);size,kind=struct.unpack_from('<I4s',blob,20+j);old=blob[28+j:]
    check(kind==b'BIN\0' and size==len(old) and len(d['buffers'])==1,'Expected single BIN')
    def read(i):
        a=d['accessors'][i];view=d['bufferViews'][a['bufferView']]
        check('sparse' not in a and view['buffer']==0,'Unexpected sparse or external buffer')
        dt={5126:'<f4',5123:'<u2',5125:'<u4',5121:'u1'}[a['componentType']]
        cols={'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']]
        n=np.dtype(dt).itemsize
        return np.ndarray((a['count'],cols),dtype=dt,buffer=old,
            offset=view.get('byteOffset',0)+a.get('byteOffset',0),strides=(view.get('byteStride',n*cols),n))
    face,=[i for i,x in enumerate(d['materials']) if x.get('name')=='F00_000_00_Face_00_SKIN']
    mesh,=[x for x in d['meshes'] if any(p.get('material')==face for p in x['primitives'])]
    check(mesh['name']=='Face.baked','Unexpected face mesh')
    primitives=mesh['primitives'];source_pos,=set(x['attributes']['POSITION'] for x in primitives)
    pos=read(source_pos);check(len(pos)==2339 and np.isfinite(pos).all(),'Unexpected vertex stream')
    candidates=[]
    for k,p in enumerate(primitives):
        if p.get('material')!=face:continue
        idx=np.unique(read(p['indices']).ravel())
        if len(idx)==186 and np.min(pos[idx,1])>1.43 and np.max(pos[idx,1])<1.50 and np.max(np.abs(pos[idx,0]))>.108:
            candidates.append((k,idx))
    check(len(candidates)==1,'No unique reviewed ear-only primitive')
    k,ear=candidates[0]
    other=set()
    for i,p in enumerate(primitives):
        if i!=k:other.update(read(p['indices']).ravel().tolist())
    keys={tuple(np.round(pos[i],6)) for i in other}
    center=.000309
    selected=np.array([i for i in ear if i not in other and tuple(np.round(pos[i],6)) not in keys],dtype=int)
    q=pos.copy();x=pos[selected,0]-center
    w=np.clip((np.abs(x)-.080)/.028,0,1);w=w*w*(3-2*w)
    delta=-np.sign(x)*mm*.001*w
    q[selected,0]+=delta
    changed=np.flatnonzero(np.any(q!=pos,axis=1))
    check(len(changed)>30 and not any(i in other for i in changed),'Insufficient ear-only deformation or protected seam touched')
    check(np.max(np.abs(q-pos))<=mm*.001+1e-6,'Displacement exceeds review budget')
    check(np.array_equal(q[:,1:],pos[:,1:]),'Non-lateral displacement')
    new=bytearray(old);new.extend(b'\0'*(-len(new)%4));start=len(new);b=q.astype('<f4').tobytes();new.extend(b)
    view=len(d['bufferViews']);d['bufferViews'].append(dict(buffer=0,byteOffset=start,byteLength=len(b)))
    acc=len(d['accessors']);d['accessors'].append(dict(bufferView=view,componentType=5126,count=len(q),type='VEC3',min=q.min(0).tolist(),max=q.max(0).tolist()))
    for p in primitives:p['attributes']['POSITION']=acc
    d['buffers'][0]['byteLength']=len(new);enc=json.dumps(d,separators=(',',':'),ensure_ascii=False).encode();enc+=b' '*(-len(enc)%4)
    result=struct.pack('<4sIII4s',b'glTF',2,28+len(enc)+len(new),len(enc),b'JSON')+enc+struct.pack('<I4s',len(new),b'BIN\0')+new
    check(result[-len(new):][:len(old)]==old and source_asset.read_bytes()==blob,'Original buffer modified')
    # Verify source JSON except the intended shared POSITION references and appended accessor/view/buffer size.
    restore=json.loads(enc);restore['accessors'].pop();restore['bufferViews'].pop();restore['buffers'][0]['byteLength']=len(old)
    for p in restore['meshes'][0]['primitives']:p['attributes']['POSITION']=source_pos
    check(restore==json.loads(blob[20:20+j]),'Unrelated GLB JSON changed')
    label=f'ear-fit-{mm:g}mm';target=source_asset.parent/f'{label}.vrm';outmf=mf.parent/f'{label}.asset.json';outproj=root/f'{label}.project.json'
    manifest['runtime'].update(entry=target.name,sha256=sha(result))
    manifest['provenance']['author']+='; Fate Engine bounded ear fit candidate';manifest['provenance']['source']+='; native/tools/author_shino_ear_fit_candidate.py'
    cfg['character']['asset_manifest']=outmf.relative_to(root).as_posix()
    receipt=dict(source_sha256=PIN,derived_sha256=sha(result),ear_vertex_count=len(ear),changed_vertices=len(changed),
                 protected_vertices=len(other),max_displacement_mm=float(np.max(np.abs(q-pos))*1000),original_bin_bytes_preserved=len(old),artistic_accepted=False)
    files=[(target,result),(outmf,encoded(manifest)),(outproj,encoded(cfg)),(root/f'{label}.receipt.json',encoded(receipt))]
    check(not any(p.exists() for p,b in files),'Refusing to overwrite earlier candidate')
    for p,b in files:
        with p.open('xb') as file:file.write(b)
    check(project.read_bytes()==source and mf.read_bytes()==manifest_raw and source_asset.read_bytes()==blob,'Original changed')
    print(receipt)
if __name__=='__main__':
    a=argparse.ArgumentParser();a.add_argument('project',type=Path);a.add_argument('--mm',type=float,choices=[2.5,4.5],required=True);p=a.parse_args();author(p.project,p.mm)
