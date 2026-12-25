#!/usr/bin/env python3
"""Author a measured one-second air pose from the pinned CC0 Shino rig and Air clip.

This is a rig-specific candidate authoring tool, not a general jump/IK solver.
It adds only signed project-local motion references; the physical jump is untouched.
"""
import argparse
import copy
import json
import math
import struct
from pathlib import Path
import numpy as np
from author_shino_arm_clearance import unit, mul, inv, sample, sha, encode_clip

MODEL_SHA='6c0b4292fc960c1cae395299897fb8a31078a1673b41700e07be3a67d93e8291'
SOURCE_AIR_SHA='419e6185a2e2b64cf7a40849db40b3c27fb4e593a4f25aeca38a22d99a7a9ca2'
ARM45_SHA='8961e020bd64c8400f40f09e567f09c7881adea92dc63d0ef796274b71e51b04'
RETIME_SHA='d18689eb3d93e60fe7e771a5dd4f52096d6c2d9ef51d3b3d37df351d6ff1cdca'
ACTION_SHA='a40203594076162d54ab6ba25c88279ede1e0e1dc788c8d52847874279eac44f'

def author(source,output,action):
    source=source.resolve(strict=True)
    root=source.parent
    if output.parent.resolve(strict=True)!=root or output.exists():
        raise ValueError("Choose a new output Project descriptor in the original Project folder")
    project_bytes=source.read_bytes()
    project=json.loads(project_bytes)
    manifest=(root/project['character']['asset_manifest']).resolve(strict=True)
    if not manifest.is_relative_to(root):
        raise ValueError("Character manifest outside Project")
    m=json.loads(manifest.read_bytes())
    model=(manifest.parent/m['runtime']['entry']).resolve(strict=True)
    if not model.is_relative_to(root) or m['license']['id']!='CC0-1.0':
        raise ValueError("Requires pinned redistributable source")
    blob=model.read_bytes()
    if sha(blob)!=m['runtime']['sha256'] or sha(blob)!=MODEL_SHA:
        raise ValueError("Requires the verified Shino waist-fit rig")
    n=struct.unpack_from('<I',blob,12)[0]
    rig=json.loads(blob[20:20+n])
    nodes=rig['nodes']; parent={c:i for i,node in enumerate(nodes) for c in node.get('children',[])}
    human={x['bone']:x['node'] for x in rig['extensions']['VRM']['humanoid']['humanBones']}
    ref=project['character']['locomotion']['air']
    prior=(root/ref['path']).resolve(strict=True)
    if not prior.is_relative_to(root):
        raise ValueError("Motion outside Project")
    raw=prior.read_bytes()
    if sha(raw)!=ref['sha256'] or sha(raw)!=SOURCE_AIR_SHA:
        raise ValueError("Requires the pinned original CC0 Air clip")
    clip=json.loads(raw)
    tracks={t['node']:t['rotation_xyzw'] for t in clip['tracks']}
    original=copy.deepcopy(tracks)
    def world(i,t,keys):
        name=nodes[i].get('name')
        q=sample(keys[name],t) if name in keys else np.array(nodes[i].get('rotation',[0,0,0,1]))
        return mul(world(parent[i],t,keys),q) if i in parent else unit(q)
    for side,sign in [('left',1),('right',-1)]:
        name=nodes[human[side+'UpperArm']]['name']
        a=math.radians(sign*45);q=np.array([0,0,math.sin(a/2),math.cos(a/2)])
        tracks[name][:]=[[k[0],*mul(q,np.array(k[1:])).tolist()] for k in original[name]]
    intermediate=copy.deepcopy(tracks)
    for side in ('left','right'):
        i=human[side+'LowerArm'];name=nodes[i]['name']
        a=math.radians(-20);q=np.array([math.sin(a/2),0,0,math.cos(a/2)])
        ts=set(k[0] for k in intermediate[name]);node=i
        while node in parent:
            node=parent[node];ts.update(k[0] for k in intermediate.get(nodes[node].get('name'),[]))
        new=[]
        for t in sorted(ts):
            par=world(parent[i],t,intermediate);local=sample(intermediate[name],t)
            new.append([t,*mul(mul(inv(par),mul(q,par)),local).tolist()])
        tracks[name][:]=new
    if sha(encode_clip(clip))!=ARM45_SHA:
        raise ValueError("Arm-authoring fingerprint changed")
    duration=clip['duration_seconds']
    clip['duration_seconds']=1.0
    for t in clip['tracks']:
        for k in t['rotation_xyzw']: k[0]/=duration
    if sha(encode_clip(clip))!=RETIME_SHA:
        raise ValueError("Air retiming fingerprint changed")
    if action:
        old=copy.deepcopy(tracks)
        targets={}
        for side in ('left','right'):
            targets[side+'UpperLeg']=[(0,0),(.15,-7),(.45,-(20 if side=='left' else 14)),(.7,-7),(1,0)]
            targets[side+'LowerLeg']=[(0,0),(.15,11),(.45,30 if side=='left' else 24),(.7,11),(1,0)]
            targets[side+'UpperArm']=[(0,0),(.12,-8),(.38,-16),(.7,-4),(1,0)]
            targets[side+'LowerArm']=[(0,0),(.12,-8),(.38,-22),(.7,-6),(1,0)]
        for semantic,keys in targets.items():
            i=human[semantic];name=nodes[i]['name'];prev=copy.deepcopy(tracks)
            ts=set(k[0] for k in old[name]);ts.update(a for a,_ in keys);node=i
            while node in parent:
                node=parent[node];ts.update(k[0] for k in prev.get(nodes[node].get('name'),[]))
            new=[]
            for t in sorted(ts):
                a=math.radians(float(np.interp(t,[a for a,b in keys],[b for a,b in keys])))
                q=np.array([math.sin(a/2),0,0,math.cos(a/2)])
                par=world(parent[i],t,prev);local=sample(old[name],t)
                new.append([t,*mul(mul(inv(par),mul(q,par)),local).tolist()])
            tracks[name][:]=new
        names={nodes[human[k]]['name'] for k in targets}
        if any(tracks[k]!=old[k] for k in old if k not in names):
            raise ValueError("Unexpected non-limb animation change")
        if sha(encode_clip(clip))!=ACTION_SHA:
            raise ValueError("Air action fingerprint changed")
    motion=output.with_suffix('.motion.json')
    if motion.exists(): raise FileExistsError("Preserve earlier authored clip")
    result=encode_clip(clip)
    project['character']['locomotion']['air']={'path':motion.name,'sha256':sha(result)}
    project['character']['locomotion']['air_playback']='one_shot'
    with motion.open('xb') as f: f.write(result)
    with output.open('x') as f: f.write(json.dumps(project,indent=2)+'\n')
    if source.read_bytes()!=project_bytes or prior.read_bytes()!=raw:
        raise ValueError("Original motion or project changed")
    print(sha(result),output)

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('source',type=Path);ap.add_argument('output',type=Path)
    ap.add_argument('--action',action='store_true',help='Additional authored knee-tuck and arm gesture')
    a=ap.parse_args()
    try: author(a.source,a.output,a.action)
    except (ValueError,OSError,KeyError) as e: ap.exit(2,f"Air authoring failed: {e}\n")
