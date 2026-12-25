#!/usr/bin/env python3
"""Author signed Shino idle + run arm clearance from the selected 30Hz waist-fit project.
Only upper-arm and forearm tracks change; existing source/motion/asset bytes are retained.
This is a constrained reviewed rig candidate, not general collision-free IK.
"""
import argparse, copy, hashlib, json, math, struct
from pathlib import Path
import numpy as np


def sha(b): return hashlib.sha256(b).hexdigest()
def unit(q): return q / np.linalg.norm(q)
def local_mul(a,b):
    v=np.array(a[:3]); w=a[3]; u=np.array(b[:3]); s=b[3]
    return np.r_[w*u+s*v+np.cross(v,u),w*s-np.dot(v,u)]
def mul(a,b):
    return unit(np.array([*(a[3]*b[:3]+b[3]*a[:3]+np.cross(a[:3],b[:3])),a[3]*b[3]-np.dot(a[:3],b[:3])]))
def inv(q): return np.array([-q[0],-q[1],-q[2],q[3]])
def slerp(a,b,u):
    a=unit(np.array(a)); b=unit(np.array(b)); d=float(np.dot(a,b))
    if d<0: b=-b; d=-d
    if d>.9995: return unit((1-u)*a+u*b)
    angle=math.acos(max(-1,min(1,d)))
    return unit((math.sin((1-u)*angle)*a+math.sin(u*angle)*b)/math.sin(angle))
def sample(keys,t):
    if t<=keys[0][0]: return np.array(keys[0][1:])
    for i in range(1,len(keys)):
        if t<=keys[i][0]:
            a,b=keys[i-1],keys[i]
            return slerp(a[1:],b[1:],(t-a[0])/(b[0]-a[0]))
    return np.array(keys[-1][1:])
def encode_clip(clip): return (json.dumps(clip,separators=(',',':'))+'\n').encode()

def author(project_path,idle_deg,upper_deg,forearm_deg):
    source=project_path.resolve(strict=True);root=source.parent;project_bytes=source.read_bytes();project=json.loads(project_bytes)
    assert project['character']['presentation_pose_hz']==30
    manifest=root/project['character']['asset_manifest'];m=json.loads(manifest.read_bytes());model=manifest.parent/m['runtime']['entry'];blob=model.read_bytes()
    if sha(blob)!=m['runtime']['sha256'] or sha(blob)!='6c0b4292fc960c1cae395299897fb8a31078a1673b41700e07be3a67d93e8291' or m['license']['id']!='CC0-1.0':
        raise ValueError('Requires exact verified Shino waist-fit asset')
    jlen=struct.unpack_from('<I',blob,12)[0];rig=json.loads(blob[20:20+jlen]);nodes=rig['nodes'];parent={c:i for i,node in enumerate(nodes) for c in node.get('children',[])}
    human={x['bone']:x['node'] for x in rig['extensions']['VRM']['humanoid']['humanBones']}
    loco=project['character']['locomotion'];ids={}
    for slot in ('idle','move'):
        ref=loco[slot];p=root/ref['path'];raw=p.read_bytes();assert sha(raw)==ref['sha256'];ids[slot]=(p,raw)
    assert sha(ids['idle'][1])=='aaea3099de3f05e922f9bcc99a4050f9330c556c1b6947389404397421ad0721'
    def upper(raw,deg):
        clip=json.loads(raw);names={nodes[human['leftUpperArm']]['name']:-1,nodes[human['rightUpperArm']]['name']:1}
        for tr in clip['tracks']:
            if tr['node'] not in names:continue
            a=math.radians(deg*names[tr['node']]);q=np.array([0,0,math.sin(a/2),math.cos(a/2)])
            tr['rotation_xyzw']=[[k[0],*unit(local_mul(q,k[1:])).tolist()] for k in tr['rotation_xyzw']]
        original=json.loads(raw)
        assert all(a==b for a,b in zip(original['tracks'],clip['tracks']) if a['node'] not in names)
        return clip
    idle=upper(ids['idle'][1],idle_deg);move=upper(ids['move'][1],upper_deg)
    tracks={t['node']:t['rotation_xyzw'] for t in move['tracks']};old=copy.deepcopy(tracks)
    def world(i,t):
        q=sample(old[nodes[i]['name']],t) if nodes[i].get('name') in old else np.array(nodes[i].get('rotation',[0,0,0,1]))
        return mul(world(parent[i],t),q) if i in parent else unit(q)
    changed=set()
    for side,sign in [('left',-1),('right',1)]:
        joint=human[side+'LowerArm'];name=nodes[joint]['name'];assert name in tracks
        angle=math.radians(sign*forearm_deg);q=np.array([0,0,math.sin(angle/2),math.cos(angle/2)]);ts=set(k[0] for k in old[name]);node=joint
        while node in parent:
            node=parent[node];ts.update(k[0] for k in old.get(nodes[node].get('name'),[]))
        new=[]
        for t in sorted(ts):
            par=world(parent[joint],t);local=sample(old[name],t);v=mul(mul(inv(par),mul(q,par)),local);new.append([t,*v.tolist()])
        tracks[name][:]=new;changed.add(name)
    assert all(tracks[k]==old[k] for k in old if k not in changed)
    prefix=f'{source.stem}-armclear-{idle_deg}-{upper_deg}-{forearm_deg}'
    idle_file=root/(prefix+'.idle.motion.json');move_file=root/(prefix+'.move.motion.json');target=root/(prefix+'.project.json');receipt=root/(prefix+'.receipt.json')
    if any(x.exists() for x in (idle_file,move_file,target,receipt)):raise FileExistsError('Preserve previous candidates')
    idle_bytes=encode_clip(idle);move_bytes=encode_clip(move);idle_file.write_bytes(idle_bytes);move_file.write_bytes(move_bytes)
    loco['idle']={'path':idle_file.name,'sha256':sha(idle_bytes)};loco['move']={'path':move_file.name,'sha256':sha(move_bytes)}
    target.write_text(json.dumps(project,indent=2)+'\n');receipt.write_text(json.dumps({'source_asset_sha256':sha(blob),'source_idle_sha256':sha(ids['idle'][1]),'source_move_sha256':sha(ids['move'][1]),'idle_sha256':sha(idle_bytes),'move_sha256':sha(move_bytes),'idle_outward_deg':idle_deg,'move_upper_outward_deg':upper_deg,'move_forearm_world_outward_deg':forearm_deg,'other_tracks_unchanged':True,'artist_acceptance':False},indent=2)+'\n')
    assert source.read_bytes()==project_bytes and all(p.read_bytes()==raw for p,raw in ids.values())
    print(target)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('project',type=Path);parser.add_argument('--idle-outward-deg',type=int,choices=(3,6,10),default=3);parser.add_argument('--upper-outward-deg',type=int,choices=(4,8,12),default=8);parser.add_argument('--forearm-outward-deg',type=int,choices=(8,12,14,16),default=14);args=parser.parse_args();author(args.project,args.idle_outward_deg,args.upper_outward_deg,args.forearm_outward_deg)
