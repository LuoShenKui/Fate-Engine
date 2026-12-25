#!/usr/bin/env python3
"""Signed candidate: stance-dependent upper-torso compression and stable gaze.
Bounded opt-in authoring for the supported normalized CC0 rig contract.
This is not a generic re-targeter or an engine timing/physics change.
"""
import argparse,copy,hashlib,json,math,struct
from pathlib import Path
import numpy as np
try:
    from scipy.spatial.transform import Rotation,Slerp
except ImportError as e:
    raise SystemExit("Offline torso authoring requires NumPy and SciPy; native engine does not depend on them.") from e

def sha(b):return hashlib.sha256(b).hexdigest()
def enc(v):return (json.dumps(v,indent=2)+'\n').encode()
def under(root,path):
    q=(root/path).resolve(strict=True)
    if not q.is_relative_to(root):raise ValueError('Dependency outside source project')
    return q

def author(source,out,amplitude):
    if amplitude not in (2.,3.):raise ValueError('only bounded 2/3 degree trials')
    source=source.resolve(strict=True);root=source.parent;out=out.resolve()
    if out.parent!=root or out==source or not out.name.endswith('.project.json') or out.exists():
        raise ValueError('new sibling descriptor required')
    src=source.read_bytes();project=json.loads(src);loc=project['character']['locomotion']
    manifest=under(root,project['character']['asset_manifest']);manifest_raw=manifest.read_bytes();m=json.loads(manifest_raw)
    model=under(root,manifest.parent/m['runtime']['entry']);model_raw=model.read_bytes()
    if sha(model_raw)!=m['runtime']['sha256'] or m['license']['id']!='CC0-1.0':raise ValueError('verified CC0 model required')
    glb_len=struct.unpack_from('<I',model_raw,12)[0];rig=json.loads(model_raw[20:20+glb_len]);nodes=rig['nodes']
    node_names=[x.get('name') for x in nodes]
    names={n:i for i,n in enumerate(node_names) if n is not None}
    if len(names)!=len([n for n in node_names if n is not None]):raise ValueError('duplicate rig node names')
    parent={}
    for i,n in enumerate(nodes):
        for j in n.get('children',[]):
            if not isinstance(j,int) or not 0<=j<len(nodes) or j in parent or j==i:raise ValueError('invalid rig parent')
            parent[j]=i
    for i in range(len(nodes)):
        seen=set()
        while i in parent:
            if i in seen:raise ValueError('cyclic rig hierarchy')
            seen.add(i);i=parent[i]
    move=under(root,loc['move']['path']);raw=move.read_bytes()
    if sha(raw)!=loc['move']['sha256']:raise ValueError('source motion digest differs')
    base=json.loads(raw);clip=copy.deepcopy(base);duration=base['duration_seconds'];tracks={t['node']:t for t in base['tracks']}
    if base.get('version')!=1 or not math.isfinite(duration) or duration<=0 or len(tracks)!=len(base['tracks']):raise ValueError('invalid native motion clip')
    for n,tr in tracks.items():
        if n not in names:raise ValueError('motion node missing from signed rig')
        if 'rotation_xyzw' not in tr:continue
        k=np.asarray(tr['rotation_xyzw'],float)
        if k.ndim!=2 or k.shape[1]!=5 or not np.all(np.isfinite(k)) or len(k)<1 or k[0,0]<0 or k[-1,0]>duration+1e-7 or np.any(np.diff(k[:,0])<=0) or np.max(np.abs(np.sum(k[:,1:]**2,axis=1)-1))>1e-4:raise ValueError('invalid rotation key')
    focus=['J_Bip_C_Spine','J_Bip_C_Chest','J_Bip_C_Head'];targets=set(focus)
    for n in focus:
        if n not in names or n not in tracks or set(tracks[n])!={'node','rotation_xyzw'} or nodes[names[n]].get('rotation',[0,0,0,1])!=[0,0,0,1]:raise ValueError('unexpected authored local axis')
    # Derive compression peaks at the middle of existing protected stance windows.
    stance=[loc['walk_support'][k]['phase'] for k in ('right','left')]
    if any(len(x)!=3 or not all(math.isfinite(v) for v in x) or not 0<=x[0]<x[1]<=1 or not 0<=x[2]<=.5 for x in stance):raise ValueError('invalid support phase')
    if stance[0][1]>=stance[1][0]:raise ValueError('unsupported overlapping or reversed stance')
    peaks=[.5*(x[0]+x[1]) for x in stance];p0,p1=peaks
    points=[(p0,1.),((p0+p1)*.5,-1.),(p1,1.),((p1+p0+1)*.5,-1.),(p0+1,1.)]
    def pulse(x):
        x=x%1
        if x<p0:x+=1
        for (a,u),(b,v) in zip(points,points[1:]):
            if a<=x<=b:
                z=(x-a)/(b-a);return u+(v-u)*.5*(1-math.cos(math.pi*z))
        raise ValueError('invalid phase')
    def sample_track(n,t):
        tr=tracks.get(n)
        if tr and 'rotation_xyzw' in tr:
            k=np.asarray(tr['rotation_xyzw'],float);q=Rotation.from_quat(k[:,1:])
            if len(k)==1:return q[0]
            return Slerp(k[:,0],q)(np.clip(t,k[0,0],k[-1,0]))
        return Rotation.from_quat(nodes[names[n]].get('rotation',[0,0,0,1]))
    def world_rot(index,t,overrides,cache):
        if index in cache:return cache[index]
        n=nodes[index];name=n.get('name')
        local=overrides.get(name)
        if local is None:local=sample_track(name,t) if name in names else Rotation.from_quat(n.get('rotation',[0,0,0,1]))
        world=world_rot(parent[index],t,overrides,cache)*local if index in parent else local
        cache[index]=world;return world
    # Preserve the source gaze world orientation (not position) while the
    # thorax bends. This is an exact parent-frame counterrotation at sampled keys.
    ts=sorted(set([0.,duration]+[float(k[0]) for n in focus for k in tracks[n]['rotation_xyzw']]+[i/120 for i in range(1,math.ceil(duration*120)) if i/120<duration]))
    ts=[float(np.float32(x)) for x in ts]
    # Float32 key times can coincide with source final key only at the endpoint.
    ts=sorted(set(ts));ts=[min(x,duration) for x in ts];ts=sorted(set(ts))
    if ts[0]!=0 or ts[-1]!=duration:raise ValueError('unexpected endpoint')
    results={n:[] for n in focus};max_diff={n:0. for n in focus};head_error=0.
    for t in ts:
        phase=t/duration;v=pulse(phase)
        # -X leans the reviewed -Z-facing model forward under stance compression.
        base_local={n:sample_track(n,t) for n in focus}
        over={focus[0]:base_local[focus[0]]*Rotation.from_rotvec([-math.radians(amplitude*v),0,0]),
              focus[1]:base_local[focus[1]]*Rotation.from_rotvec([-math.radians(amplitude*.35*v),0,0])}
        head_id=names[focus[2]]
        old_head=world_rot(head_id,t,{},{});new_parent=world_rot(parent[head_id],t,over,{})
        over[focus[2]]=new_parent.inv()*old_head
        head_error=max(head_error,float((world_rot(head_id,t,over,{}).inv()*old_head).magnitude()*180/math.pi))
        for n in focus:
            q=over[n].as_quat()
            if results[n] and np.dot(q,results[n][-1][1:])<0:q=-q
            results[n].append([float(t),*map(float,q)])
            max_diff[n]=max(max_diff[n],float((base_local[n].inv()*over[n]).magnitude()*180/math.pi))
    for n in focus:
        # Original last key equals original first rotation; authored loop must too.
        if (Rotation.from_quat(results[n][0][1:]).inv()*Rotation.from_quat(results[n][-1][1:])).magnitude()>1e-5:raise ValueError('loop is not closed')
        results[n][-1][1:]=results[n][0][1:]
    for tr in clip['tracks']:
        if tr['node'] in targets:tr['rotation_xyzw']=results[tr['node']]
    if not all(a==b for a,b in zip(base['tracks'],clip['tracks']) if a['node'] not in targets):raise ValueError('unexpected non-target track mutation')
    b=enc(clip);name=out.name.removesuffix('.project.json');asset=root/(name+'-'+sha(b)+'.move.motion.json');receipt=root/(name+'.receipt.json')
    if asset.exists() or receipt.exists():raise FileExistsError('candidate output already exists')
    loc['move']={'path':asset.name,'sha256':sha(b)}
    record={'source_project_sha':sha(src),'source_model_sha':sha(model_raw),'source_move_sha':sha(raw),'derived_move_sha':sha(b),'amplitude_degrees':amplitude,'stance_peaks':peaks,'new_keys_each':len(ts),'max_local_deviation_degrees':max_diff,'max_head_world_orientation_error_at_keys_degrees':head_error,'all_other_tracks_exact':True,'physical_and_visual_acceptance_pending':True}
    for q,v in [(source,src),(manifest,manifest_raw),(model,model_raw),(move,raw)]:
        if q.read_bytes()!=v:raise ValueError('source changed during authoring')
    created=[]
    try:
        for q,v in [(asset,b),(out,enc(project)),(receipt,enc(record))]:
            with q.open('xb') as f:created.append(q);f.write(v)
    except Exception:
        for q in reversed(created):q.unlink()
        raise
    return record

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('output',type=Path);p.add_argument('--amplitude',type=float,choices=(2.,3.),required=True)
    a=p.parse_args();print(json.dumps(author(a.source,a.output,a.amplitude),indent=2))
