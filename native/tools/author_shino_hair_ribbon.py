#!/usr/bin/env python3
"""Non-destructive graphic hair-band candidates for the reviewed CC0 Shino rig.

Only the embedded painted spec mask is replaced by append-only GLB data.
The face guard is rebound to the new whole-asset digest after confirming
geometry, weights, UV, camera morphs, alpha and original binary data stay
unchanged. The actual visual candidate still requires native scene acceptance.
"""
import argparse
import copy
import hashlib
import io
import json
from pathlib import Path
import struct
import numpy as np
from PIL import Image

PIN='6c0b4292fc960c1cae395299897fb8a31078a1673b41700e07be3a67d93e8291'
MASK='F00_000_Hair_00_spe'
PALETTES={'narrow':(.72,0.),'double':(.68,.22)}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def path_in(root, ref):
    p=(root/ref).resolve(strict=True)
    if not p.is_relative_to(root):
        raise ValueError('Source dependency outside Project')
    return p


def smooth(v,r=18):
    x=np.arange(-r,r+1)
    k=np.exp(-.5*(x/(r/2.5))**2);k/=k.sum()
    return np.convolve(np.pad(v,(r,r),mode='reflect'),k,mode='valid')


def author(project_path,output,label):
    source=project_path.resolve(strict=True);root=source.parent
    if output.parent.resolve(strict=True)!=root or not output.name.endswith('.project.json'):
        raise ValueError('Choose new .project.json in original Project directory')
    if output.exists() or output.is_symlink():
        raise FileExistsError('Preserve existing candidate')
    raw_project=source.read_bytes()
    project=json.loads(raw_project)
    manifest=path_in(root,project['character']['asset_manifest'])
    raw_manifest=manifest.read_bytes();m=json.loads(raw_manifest)
    old=path_in(root,manifest.parent/m['runtime']['entry']);blob=old.read_bytes()
    if sha(blob)!=PIN or m['runtime']['sha256']!=PIN or m['license']['id']!='CC0-1.0':
        raise ValueError('Expected exact reviewed CC0 Shino rig')
    if m['camera_morph_guard']['asset_sha256']!=PIN:
        raise ValueError('Original camera guard digest does not match the asset')
    magic,v,ln,jlen,k=struct.unpack_from('<4sIII4s',blob)
    if (magic,v,ln,k)!=(b'glTF',2,len(blob),b'JSON'):
        raise ValueError('Invalid GLB header')
    blen,bkind=struct.unpack_from('<I4s',blob,20+jlen)
    if bkind!=b'BIN\0' or len(blob)!=28+jlen+blen:
        raise ValueError('Invalid GLB binary')
    doc=json.loads(blob[20:20+jlen]);orig=blob[28+jlen:]
    if len(doc['buffers'])!=1:
        raise ValueError('External GLB buffers unsupported')
    im,=(x for x in doc['images'] if x.get('name')==MASK)
    view=doc['bufferViews'][im['bufferView']]
    if view['buffer']!=0:
        raise ValueError('Unexpected external image')
    offset=view.get('byteOffset',0);raw_mask=orig[offset:offset+view['byteLength']]
    image=Image.open(io.BytesIO(raw_mask)).convert('RGBA');a=np.array(image)
    if image.size!=(512,1024) or not np.array_equal(a[:,:,0],a[:,:,1]) or not np.array_equal(a[:,:,0],a[:,:,2]):
        raise ValueError('Unexpected painted grayscale mask')
    g=a[:,:,0].astype(float)/255.;y=np.arange(g.shape[0])[:,None];mass=np.maximum(g-.08,0.);sum0=mass.sum(0)
    if not np.all(sum0>0):
        raise ValueError('Unexpected empty mask column')
    center=(mass*y).sum(0)/sum0;spread=np.sqrt((mass*(y-center)**2).sum(0)/sum0)
    center=smooth(center);spread=smooth(spread);amp=smooth(g.max(0));half=spread*1.55
    def soft_band(c,w,feather):
        t=np.clip((1.+feather-np.abs(y-c)/np.maximum(w,1))/(2*feather),0,1)
        return t*t*(3-2*t)
    width,secondary=PALETTES[label]
    primary=soft_band(center,half*width,.20);low=soft_band(center+half*1.28,half*.23,.30)
    gray=np.rint(np.clip(primary*amp + secondary*low*amp,0,1)*255).astype(np.uint8)
    rgba=np.dstack([gray,gray,gray,a[:,:,3]])
    if not np.array_equal(rgba[:,:,3],a[:,:,3]):
        raise ValueError('Alpha changed')
    sink=io.BytesIO();Image.fromarray(rgba,'RGBA').save(sink,format='PNG',compress_level=6);texture=sink.getvalue()
    d=copy.deepcopy(doc);raw=bytearray(orig);raw.extend(b'\0'*(-len(raw)%4))
    newindex=len(d['bufferViews']);d['bufferViews'].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(texture)));raw.extend(texture)
    next(x for x in d['images'] if x.get('name')==MASK)['bufferView']=newindex
    d['buffers'][0]['byteLength']=len(raw);raw.extend(b'\0'*(-len(raw)%4))
    if {k for k in doc if doc[k]!=d[k]}!={'buffers','bufferViews','images'} or raw[:len(orig)]!=orig:
        raise ValueError('Original mesh/skin/morph data changed')
    encoded=json.dumps(d,ensure_ascii=False,separators=(',',':')).encode();encoded+=b' '*(-len(encoded)%4)
    glb=struct.pack('<4sIII4s',b'glTF',2,28+len(encoded)+len(raw),len(encoded),b'JSON')+encoded+struct.pack('<I4s',len(raw),b'BIN\0')+raw
    h=sha(glb);folder=root/f'character-hair-ribbon-{label}-{h}'
    if folder.exists() or folder.is_symlink():
        raise FileExistsError('Preserve selected earlier candidate')
    v=copy.deepcopy(m);v['runtime'].update(entry='hair-art.vrm',sha256=h)
    v['asset']['id']=f'fate.character.derived.hairribbon.{h}';v['asset']['name']+=f' ({label} painted band candidate)'
    v['camera_morph_guard']['asset_sha256']=h;v['provenance']['author']+='; Fate Engine (painted highlight ribbon candidate)'
    project['character']['asset_manifest']=(folder/'character.asset.json').relative_to(root).as_posix()
    receipt={'source_sha':sha(blob),'new_sha':h,'mask_original_sha':sha(raw_mask),'mask_new_sha':sha(texture),
             'only_texture_image_binding_changed':True,'all_original_binary_preserved':True,'alpha_exact':True,'artist_acceptance':False}
    if any(p.read_bytes()!=prior for p,prior in ((source,raw_project),(manifest,raw_manifest),(old,blob))):
        raise ValueError('Source changed during authoring')
    folder.mkdir();created=[]
    try:
        for p,v in ((folder/'hair-art.vrm',glb),(folder/'character.asset.json',(json.dumps(v,indent=2)+'\n').encode()),
                    (folder/'receipt.json',(json.dumps(receipt,indent=2)+'\n').encode()),(output,(json.dumps(project,indent=2)+'\n').encode())):
            with p.open('xb') as f:
                created.append(p);f.write(v)
    except Exception:
        for p in reversed(created):p.unlink()
        folder.rmdir()
        raise
    return receipt


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path);parser.add_argument('output',type=Path)
    parser.add_argument('--style',choices=PALETTES,required=True)
    args=parser.parse_args();print(json.dumps(author(args.source,args.output,args.style),indent=2))
