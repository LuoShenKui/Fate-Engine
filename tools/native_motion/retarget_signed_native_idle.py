"""Transfer an already signed native rotation-only idle between verified VRM0 rigs."""
import argparse,hashlib,json,math,sys
from pathlib import Path
from retarget_mesh2motion_walk import read_pinned,rig,resolve_target,validate_custom_target,unit,mul,inv,IDENTITY

def sha(b):return hashlib.sha256(b).hexdigest()
def signed_asset(base,binding):
    manifest=base/binding['asset_manifest'];data=json.loads(manifest.read_text());runtime=data['runtime']
    asset=manifest.parent/runtime['entry'];return read_pinned(asset,runtime['sha256'])[0]
def retarget(src, dst, idle):
    validate_custom_target(src);validate_custom_target(dst)
    sm,dm=resolve_target(src),resolve_target(dst)
    sn,_,sp=rig(src);dn,_,dp=rig(dst)
    names={sn[i]['name']:k for k,i in sm.items()}
    if len(names)!=len(sm):raise ValueError('Source mapped names not unique')
    def heading(mapping,pose):
        a,b=pose(mapping['thigh_l'])[1],pose(mapping['thigh_r'])[1]
        return math.atan2(b[2]-a[2],b[0]-a[0])
    yaw=heading(sm,sp)-heading(dm,dp)
    align=(0,math.sin(yaw/2),0,math.cos(yaw/2))
    tracks=[];seen=set()
    for track in idle['tracks']:
        role=names[track['node']]
        if role in seen:raise ValueError('Duplicate signed motion role')
        seen.add(role);i,j=sm[role],dm[role]
        basis=mul(inv(dp(j)[0]),mul(align,sp(i)[0]))
        rs=unit(sn[i].get('rotation',IDENTITY));rd=unit(dn[j].get('rotation',IDENTITY))
        keys=[]
        for t,*q in track['rotation_xyzw']:
            if not math.isfinite(t) or not 0<=t<=idle['duration_seconds'] or (keys and t<=keys[-1][0]):
                raise ValueError('Bad signed key time')
            q=unit(q);delta=mul(basis,mul(mul(inv(rs),q),inv(basis)));rot=unit(mul(rd,delta))
            if keys and sum(a*b for a,b in zip(keys[-1][1:],rot))<0:rot=tuple(-x for x in rot)
            keys.append([t,*rot])
        if not keys:raise ValueError('No key')
        tracks.append({'node':dn[j]['name'],'rotation_xyzw':keys})
    if seen!=set(sm):raise ValueError('Incomplete native humanoid motion roles')
    return {'version':1,'duration_seconds':idle['duration_seconds'],'tracks':tracks}
def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('target',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
    source=json.loads(a.source.read_text());target=json.loads(a.target.read_text())
    sb=source['character'];tb=target['additional_actors'][0]['character'];ref=sb['locomotion']['idle']
    raw=(a.source.parent/ref['path']).read_bytes()
    if sha(raw)!=ref['sha256']:raise ValueError('Idle source digest mismatch')
    src=signed_asset(a.source.parent,sb);dst=signed_asset(a.target.parent,tb)
    out=(json.dumps(retarget(src,dst,json.loads(raw)),separators=(',',':'),allow_nan=False)+'\n').encode()
    if a.output.exists() and a.output.read_bytes()!=out:raise ValueError('Refusing overwrite')
    if not a.output.exists():a.output.write_bytes(out)
    print('signed idle transfer',len(json.loads(out)['tracks']),sha(out), 'source',ref['sha256'])
if __name__=='__main__':main()
