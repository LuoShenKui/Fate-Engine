"""Reversible signed vest torso skin conditioning, original geometry untouched."""
from pathlib import Path
import argparse, hashlib, json, struct, copy, numpy as np

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--project",required=True,type=Path,help="Original signed native project descriptor")
    cli.add_argument("--output-project",required=True,type=Path,help="New descriptor in the same project directory")
    cli.add_argument("--slot",required=True,help="Exclusive outer Cloth material slot")
    cli.add_argument("--waist-min",type=float,default=.90,help="Bind-space lower conditioning boundary, metres")
    cli.add_argument("--waist-max",type=float,default=1.19,help="Bind-space upper conditioning boundary, metres")
    cli.add_argument("--torso-bones",nargs=4,default=["J_Bip_C_Hips","J_Bip_C_Spine","J_Bip_C_Chest","J_Bip_C_UpperChest"])
    args=cli.parse_args()
    original=args.project.resolve();output=args.output_project.resolve()
    root=original.parent
    if output.parent!=root or original==output or output.exists():
        raise ValueError("Output must be a new descriptor in the same project directory")
    if not __debug__:
        raise RuntimeError("Validation requires Python without -O")
    if not np.isfinite([args.waist_min,args.waist_max]).all() or args.waist_max-args.waist_min<.15:
        raise ValueError("Waist envelope must be finite and at least 0.15m wide")
    project=json.loads(original.read_text())
    return condition(root,project,output,args.slot,args.torso_bones,args.waist_min,args.waist_max)

def condition(root,project,output,slot,torso_bones,waist_min,waist_max):
    manifest=root/project['character']['asset_manifest'];m=json.loads(manifest.read_text())
    src=manifest.parent/m['runtime']['entry'];raw=src.read_bytes();sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(raw)==m['runtime']['sha256']==m['camera_morph_guard']['asset_sha256']
    assert m['license']['id']=='CC0-1.0'
    l=struct.unpack_from('<I',raw,12)[0];doc=json.loads(raw[20:20+l]);bin0=raw[28+l:]
    def acc(i,dtype,n):
     a=doc['accessors'][i];v=doc['bufferViews'][a['bufferView']]
     assert v['buffer']==0 and 'byteStride' not in v and 'sparse' not in a
     off=v.get('byteOffset',0)+a.get('byteOffset',0)
     return np.frombuffer(bin0,dtype=dtype,count=a['count']*n,offset=off).reshape(-1,n),off
    def inds(p):
     a=doc['accessors'][p['indices']];return acc(p['indices'],{5121:'u1',5123:'<u2',5125:'<u4'}[a['componentType']],1)[0].ravel()
    prims=[p for x in doc['meshes'] for p in x['primitives']]
    top=[(i,x) for i,mesh in enumerate(doc['meshes']) for x in mesh['primitives'] if doc['materials'][x['material']]['name']==slot];assert len(top)==1
    mesh_index,p=top[0];at=p['attributes'];assert p.get('mode',4)==4 and all(k in at for k in ('POSITION','JOINTS_0','WEIGHTS_0'))
    node=[n for n in doc['nodes'] if n.get('mesh')==mesh_index];assert len(node)==1 and 'skin' in node[0]
    faces=inds(p).reshape(-1,3);owned=np.unique(faces);assert len(owned)>0
    for q in prims:
     if q is not p and any(q['attributes'].get(k)==at[k] for k in ('POSITION','JOINTS_0','WEIGHTS_0')):
      assert not np.intersect1d(owned,inds(q)).size
    assert doc['accessors'][at['POSITION']]['componentType']==5126 and doc['accessors'][at['JOINTS_0']]['componentType']==5123 and doc['accessors'][at['WEIGHTS_0']]['componentType']==5126
    pos,_=acc(at['POSITION'],'<f4',3);joints,jo=acc(at['JOINTS_0'],'<u2',4);weights,wo=acc(at['WEIGHTS_0'],'<f4',4)
    assert len(pos)==len(joints)==len(weights) and np.isfinite(pos).all() and np.isfinite(weights).all()
    skin=doc['skins'][node[0]['skin']]['joints'];assert len(set(torso_bones))==4
    ids=[next(i for i,x in enumerate(skin) if doc['nodes'][x]['name']==n) for n in torso_bones]
    # Weld geometric seams (same bind point); only groups with pure torso influences are eligible.
    groups={};mapping={}
    for i in owned:
     key=tuple(np.rint(pos[i]*1e6).astype(int));groups.setdefault(key,[]).append(int(i));mapping[int(i)]=key
    keys=list(groups);gi={k:i for i,k in enumerate(keys)};adj=[set() for k in keys]
    for tri in faces:
     for a,b in zip(tri,np.roll(tri,-1)):
      u,v=gi[mapping[int(a)]],gi[mapping[int(b)]]
      if u!=v:adj[u].add(v);adj[v].add(u)
    rest=np.array([pos[groups[k][0]] for k in keys],float)
    w=np.zeros((len(keys),4));eligible=np.zeros(len(keys),bool);envelope=np.zeros(len(keys))
    ease=lambda a:np.clip(a,0,1)**2*(3-2*np.clip(a,0,1))
    for k,t in gi.items():
     a=groups[k];valid=True
     for i in a:
      for j,x in zip(joints[i],weights[i]):
       if x<=1e-7:continue
       if j not in ids:valid=False;break
       w[t,ids.index(j)]+=x/len(a)
     y=rest[t,1];eligible[t]=valid and waist_min<y<waist_max
     envelope[t]=ease((y-waist_min)/.05)*ease((waist_max-y)/.055)
     if valid:assert abs(w[t].sum()-1)<1e-5
    # Smooth mesh adjacency only; keep non-waist and non-torso groups exactly untouched.
    v=w.copy()
    for sweep in range(8):
     q=v.copy()
     for i,nei in enumerate(adj):
      if not eligible[i]:continue
      near=[j for j in nei if abs(w[j].sum()-1)<1e-5]
      if not near:continue
      d=np.linalg.norm(rest[near]-rest[i],axis=1);a=1/np.maximum(d,.004)
      target=np.average(v[near],axis=0,weights=a)
      blend=.65*envelope[i];q[i]=(1-blend)*v[i]+blend*target
     v=q
    newj=joints.copy();neww=weights.copy()
    for i,k in enumerate(keys):
     if not eligible[i]:continue
     val=np.maximum(v[i],0);val/=val.sum();order=np.argsort(-val,kind='stable')
     for ix in groups[k]:
      newj[ix]=np.array(ids,dtype='u2')[order];neww[ix]=val[order].astype('f4')
    changed=np.flatnonzero(np.any(newj!=joints,axis=1)|np.any(neww!=weights,axis=1));assert len(changed)>0 and set(changed)<=set(owned)
    assert np.allclose(neww[changed].sum(1),1,atol=1e-6)
    def dense(j,w,i):return np.array([sum(float(x) for ix,x in zip(j[i],w[i]) if ix==z) for z in ids])
    # Quantify observed maximum weight discontinuity reduction on the
    # independently identified outer mesh edges (not on other slots).
    edges={tuple(sorted(map(int,(a,b)))) for tri in faces for a,b in zip(tri,np.roll(tri,-1)) if a!=b}
    jumps=[(float(np.abs(dense(joints,weights,a)-dense(joints,weights,b)).sum()),float(np.abs(dense(newj,neww,a)-dense(newj,neww,b)).sum()),a,b) for a,b in sorted(edges) if eligible[gi[mapping[a]]] and eligible[gi[mapping[b]]]]
    for before,after,a,b in sorted(jumps,reverse=True)[:5]:
        print("edge",a,b,"L1 old/new",before,after)
    binary=bytearray(bin0);binary[jo:jo+newj.nbytes]=newj.tobytes();binary[wo:wo+neww.nbytes]=neww.tobytes()
    mask=np.ones(len(binary),bool);mask[jo:jo+newj.nbytes]=False;mask[wo:wo+neww.nbytes]=False
    assert np.array_equal(np.frombuffer(binary,dtype='u1')[mask],np.frombuffer(bin0,dtype='u1')[mask])
    j=json.dumps(doc,ensure_ascii=False,separators=(',',':')).encode();j+=b' '*(-len(j)%4)
    blob=struct.pack('<4sIIII',b'glTF',2,28+len(j)+len(binary),len(j),0x4e4f534a)+j+struct.pack('<II',len(binary),0x004e4942)+binary
    digest=sha(blob);folder=root/f'character-vest-weights-{digest}';folder.mkdir(exist_ok=True);asset=folder/'vest-weights.vrm'
    if asset.exists():assert sha(asset.read_bytes())==digest
    else:asset.write_bytes(blob)
    md=copy.deepcopy(m);md['asset']['id']='fate.character.derived.vestweights.'+digest;md['asset']['name']+=' (vest torso weighting candidate)'
    md['runtime'].update(entry=asset.name,sha256=digest);md['camera_morph_guard']['asset_sha256']=digest
    md['provenance']['author']+='; Fate Engine (signed vest weight conditioning candidate)';md['provenance']['source']+='; native/tools/author_vest_weights.py'
    derived_manifest=folder/'character.asset.json'
    manifest_data=(json.dumps(md,indent=2)+'\n').encode()
    if derived_manifest.exists():
        assert derived_manifest.read_bytes()==manifest_data, 'Existing derived manifest differs; refusing overwrite'
    else:
        derived_manifest.write_bytes(manifest_data)
    project['character']['asset_manifest']=str((folder/'character.asset.json').relative_to(root))
    output.write_text(json.dumps(project,indent=2)+'\n')
    print(json.dumps({'source':sha(raw),'derived':digest,'changed_exclusive_top_weights':len(changed),'all_positions_uv_normals_skirt_body_face_exact':True,'max_normalization_error':float(np.abs(neww[changed].sum(1)-1).max())}))


if __name__ == '__main__':
    main()
