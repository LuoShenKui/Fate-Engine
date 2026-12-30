"""Synthetic verifier sensitivity only; no actual native/full-run claim."""
import copy
import importlib.util
import json
from pathlib import Path
import struct
import tempfile

MODULE=Path(__file__).resolve().parents[1]/'authoring/character/verify_reviewed_rolling_sole.py'
spec=importlib.util.spec_from_file_location('rolling',MODULE)
v=importlib.util.module_from_spec(spec);spec.loader.exec_module(v)


def identity(): return [1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]


def contracts():
    out={}
    for side in (0,1):
        pivot={'version':1,'coordinate_space':'ankle_rest_local_m','sole_material':'Fate_BaseBody_Neutral','move_sha256':'1'*64,
               'heel_flat_toe_local_m':{'heel':[0,0,-.08],'flat':[0,0,.02],'toe':[0,0,.12]},'stance_keys':[[0,0],[.3125,1],[.625,1],[1,2]]}
        out[side]={'side':side,'project_sha256':'2'*64,'character_sha256':'3'*64,'material_sha256':'4'*64,'move_sha256':'1'*64,
                   'ankle_name':'Fate_Foot.'+('L' if side==0 else 'R'),'ankle_node':side+1,
                   'window':[0,.4,.015] if side==0 else [.5,.9,.015],'contact_pivot':pivot}
    return out


def fixture(cs):
    samples=[];shown=(None,None,None);revision=0;prev={}
    for frame in range(v.FRAME_COUNT):
        moving=(10<=frame<155);live=(v.f32(((frame-10)*.025)%1),1.,1) if moving else (None,None,None)
        publish=frame%5==0
        if publish:shown=live;revision+=1
        eligible=moving and shown[2]==1
        for side in (0,1):
            c=cs[side];active=eligible and v.phase_progress(c['window'],live[0]) is not None and v.phase_progress(c['window'],shown[0]) is not None
            mat=identity();local=v.sample_local(c,shown[0]) if active else None
            r={'schema':'fate.native.reviewed-sole-pivot.v1','actor':'primary','display_dt':1/60,'speed':1.,'actor_feet':[0,0,0],'published_landmarks_world':copy.deepcopy(list(c['contact_pivot']['heel_flat_toe_local_m'].values())),'frame':frame,'side':side,'live_phase':live[0],'shown_phase':shown[0],'live_weight':live[1],'shown_weight':shown[1],
               'live_state':live[2],'shown_state':shown[2],'motion_state':live[2] or 0,'grounded':True,'sprint_applied':False,
               'turn_step_active':False,'hitstop':False,'discontinuity':False,'eligible':eligible,'published':publish,'applied':False,
               'support_evaluated':eligible,'pose_revision':revision,'actor_model':identity(),'ankle_pose':identity(),'world_ankle_matrix':mat,
               'contact_local':local,'contact_world':v.transform(mat,local) if active else None,'ground_y':0. if active else None,'ground_normal':[0,1,0] if active else None,
               'previous_local_at_current_world':v.transform(mat,prev[side]) if active and prev.get(side) is not None else None}
            prev[side]=local;samples.append(r)
    fill_diagnostics(samples)
    return samples


def require(x,msg):
    if not x:raise RuntimeError(msg)


def structural_reject(cs,rows,label,fn,expected):
    dirty=copy.deepcopy(rows);fn(dirty)
    try:v.evaluate(cs,dirty)
    except ValueError as e:require(expected in str(e),f'{label}: wrong rejection {e}');return
    raise RuntimeError(label+' accepted malformed trace')


def fill_diagnostics(rows):
    prev={}
    for row in rows:
        side=row['side']; old=prev.get(side);cur=row['contact_local']
        for k in ('previous_contact_local','previous_contact_world','previous_local_at_current_world','same_point_delta','pivot_migration'):row[k]=None
        if cur is not None and old is not None:
            local,world=old; at=v.transform(row['world_ankle_matrix'],local)
            row.update(previous_contact_local=local,previous_contact_world=world,previous_local_at_current_world=at,
                       same_point_delta=v.subtract(at,world),pivot_migration=v.subtract(row['contact_world'],at))
        prev[side]=(cur,row['contact_world']) if cur is not None else None

def shift(row,axis,value):
    row['ankle_pose'][12+axis]+=value;row['world_ankle_matrix'][12+axis]+=value
    if row['contact_world'] is not None:row['contact_world'][axis]+=value
    row['published_landmarks_world']=[list(p) for p in row['published_landmarks_world']]
    for p in row['published_landmarks_world']:p[axis]+=value


def main():
    cs=contracts(); rows=fixture(cs);good=v.evaluate(cs,rows)
    require(good['reviewed_rolling_contact_pass'],'stationary actual-transform synthetic geometry should pass despite migrating local point')
    for side in ('left','right'):
        s=good['sides'][side]
        require(s['core_pairs']>=25 and s['changed_local_pairs']>0 and s['raw_adjacent_max_m']>.012 and s['core_slip_max_m']==0 and s['edge_slip_max_m']==0,'migration is not genuine drift')
        require(s['observed_unapplied_active_frames']==s['active_frames'],'unapplied supports were filtered')
    # Choose a pair in the exact signed core and an active edge pair.
    def pair_index(core):
        for i in range(2,len(rows),2):
            a,b=rows[i-2],rows[i]
            if a['contact_local'] is None or b['contact_local'] is None:continue
            progress=[v.phase_progress(cs[0]['window'],x[k]) for x in (a,b) for k in ('live_phase','shown_phase')]
            inside=all(.03-v.PHASE_TOLERANCE<=p<=.37+v.PHASE_TOLERANCE for p in progress)
            if inside==core:return i
        raise RuntimeError('synthetic test has no requested adjacent contact pair')
    core=pair_index(True);edge=pair_index(False)
    for idx,amount,kind in ((core,.004,'core-slip'),(edge,.013,'edge-slip')):
        dirty=copy.deepcopy(rows);shift(dirty[idx],0,amount);fill_diagnostics(dirty);result=v.evaluate(cs,dirty)
        require(not result['reviewed_rolling_contact_pass'] and any(f['kind']==kind for f in result['sides']['left']['failures']),f'genuine {kind} erased by migration')
    dirty=copy.deepcopy(rows);shift(dirty[core],1,.004);fill_diagnostics(dirty); result=v.evaluate(cs,dirty)
    require(not result['reviewed_rolling_contact_pass'] and any(f['kind']=='vertical' for f in result['sides']['left']['failures']),'vertical error escaped')
    structural_reject(cs,rows,'missing row',lambda x:x.pop(core),'missing presented rows')
    structural_reject(cs,rows,'duplicate frame',lambda x:x[core].update(frame=x[core-2]['frame']),'duplicate/missing/reordered')
    structural_reject(cs,rows,'forged world point',lambda x:x[core]['contact_world'].__setitem__(0,1),'actual point disagrees')
    structural_reject(cs,rows,'forged local point',lambda x:x[core]['contact_local'].__setitem__(2,1),'pivot disagrees')
    structural_reject(cs,rows,'missing ground',lambda x:x[core].update(ground_y=None),'lacks actual ground')
    structural_reject(cs,rows,'unwalkable ground',lambda x:x[core].update(ground_normal=[1,0,0]),'ground surface normal')
    structural_reject(cs,rows,'skip support evaluation',lambda x:x[core].update(support_evaluated=False),'stance was not evaluated')
    structural_reject(cs,rows,'false eligibility',lambda x:x[core].update(eligible=False),'eligibility differs')
    structural_reject(cs,rows,'invalid matrix',lambda x:x[core]['world_ankle_matrix'].__setitem__(0,0),'singular presented')
    structural_reject(cs,rows,'fabricated transform',lambda x:x[core]['world_ankle_matrix'].__setitem__(12,.03),'world ankle disagrees')
    held=next(i for i in range(2,len(rows),2) if not rows[i]['published'] and rows[i]['shown_phase'] is not None)
    structural_reject(cs,rows,'stale changed held phase',lambda x:x[held].update(shown_phase=.07),'held exposure phase')
    structural_reject(cs,rows,'forbidden inactive correction',lambda x:x[0].update(applied=True),'inactive/air')
    structural_reject(cs,rows,'forged indexed marker',lambda x:x[core]['published_landmarks_world'][0].__setitem__(0,.01),'indexed sole marker disagrees')
    structural_reject(cs,rows,'forged same point',lambda x:x[core]['same_point_delta'].__setitem__(0,.01),'previous-point trace disagrees')
    structural_reject(cs,rows,'invalid timing',lambda x:x[core].update(display_dt=.06),'timing invalid')
    wire=[]
    for side in (0,1):wire.append('ReviewedSoleContract,'+json.dumps(dict(cs[side],schema='fate.native.reviewed-sole-contract.v1',actor='primary',landmark_vertices=[[0,0],[0,1],[0,2]])))
    wire+=['ReviewedSolePivot,'+json.dumps(r) for r in rows]
    wire.append('ReviewedSoleTraceSummary,'+json.dumps({'frames':168,'submitted_frames':168,'rows':336,'complete':True}))
    v.parse_log(wire)
    try:v.parse_log(wire[:-1])
    except ValueError as e:require('summary' in str(e),'wrong missing summary rejection')
    else:raise RuntimeError('missing native summary accepted')
    # Synthetic source signature checks independently ensure CLI rejects a
    # stale Move/asset/contract. This tiny wire fixture is NOT a native GLB
    # renderer test and intentionally has only node metadata.
    with tempfile.TemporaryDirectory(prefix='fate-reviewed-sole-unit-') as tmp:
        root=Path(tmp);move=b'{"synthetic":true}';material=b'{}';(root/'move.json').write_bytes(move);(root/'material.json').write_bytes(material)
        chunk=json.dumps({'nodes':[{'name':'root'},{'name':'Fate_Foot.L'},{'name':'Fate_Foot.R'}]},separators=(',',':')).encode();chunk+=b' '*((-len(chunk))%4)
        glb=struct.pack('<4sIIII',b'glTF',2,20+len(chunk),len(chunk),0x4e4f534a)+chunk;(root/'body.glb').write_bytes(glb)
        (root/'body.asset.json').write_text(json.dumps({'runtime':{'entry':'body.glb','sha256':v.sha_bytes(glb)}}))
        chains={}
        for side,name in enumerate(('left','right')):
            pivot=copy.deepcopy(cs[side]['contact_pivot']);pivot['move_sha256']=v.sha_bytes(move)
            chains[name]={'nodes':['hip','knee',cs[side]['ankle_name']],'phase':cs[side]['window'],'max_correction_m':.08,'max_planted_slip_mps':.12,'max_support_edge_slip_mps':.6,'contact_pivot':pivot}
        desc={'character':{'binding':'player','asset_manifest':'body.asset.json','material_profile':{'path':'material.json','sha256':v.sha_bytes(material)},'locomotion':{'move':{'path':'move.json','sha256':v.sha_bytes(move)},'walk_support':chains}}}
        project=root/'synthetic.project.json';project.write_text(json.dumps(desc));signed=v.signed_contracts(project)
        require(signed[0]['ankle_node']==1 and signed[1]['ankle_node']==2,'exact signed named node')
        (root/'move.json').write_bytes(b'tampered')
        try:v.signed_contracts(project)
        except ValueError as e:require('signed Move bytes mismatch' in str(e),'wrong signature refusal')
        else:raise RuntimeError('tampered signed Move accepted')
    print('Synthetic verifier sensitivity: rolling migration is not drift, genuine core/edge/vertical errors rejected; completeness, same-point evidence, signed identity, held exposure and inactive/apply controls PASS. No actual native/fullrun claim.')


if __name__=='__main__':main()
