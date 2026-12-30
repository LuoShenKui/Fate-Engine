#!/usr/bin/env python3
"""Independent actual presented reviewed rolling sole verification.

Do not replace the historical fixed-heel/toe jog verifier. A reviewed sole
can migrate its local contact point during a roll; only that same-pose local
point difference may be removed from motion. Actual adjacent displayed foot
transforms, signed phase windows and ground measurements are authoritative.
This gate measures contact only, not skin/cloth, rendering or art acceptance.
"""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path

FRAME_COUNT = 168
CORE_LIMIT_M = .003
EDGE_LIMIT_M = .012
VERTICAL_LIMIT_M = .003
MIN_CORE_PAIRS = 25
COORD_TOLERANCE_M = 2e-6  # logging/float recomputation agreement, not error budget
PHASE_TOLERANCE = 1e-7


def require(value, message):
    if not value:
        raise ValueError(message)


def strict_json(s):
    def pairs(items):
        d={}
        for k,v in items:
            require(k not in d,f"duplicate JSON key: {k}")
            d[k]=v
        return d
    return json.loads(s,object_pairs_hook=pairs)


def sha_bytes(b):
    return hashlib.sha256(b).hexdigest()


def digest_file(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()


def valid_digest(x):
    return type(x) is str and len(x)==64 and all(c in '0123456789abcdef' for c in x)


def number(x):
    return type(x) in (int,float) and math.isfinite(x)


def vector(x,n):
    require(type(x) is list and len(x)==n and all(number(v) for v in x),f"expected finite vector length {n}")
    return x


def require_bool(x):
    require(type(x) is bool,'expected explicit boolean')
    return x


def subtract(a,b):return [x-y for x,y in zip(a,b)]
def add(a,b):return [x+y for x,y in zip(a,b)]
def norm(v):return math.hypot(*v)
def horizontal(v):return math.hypot(v[0],v[2])


def same_vector(a,b,tol=COORD_TOLERANCE_M):
    return norm(subtract(a,b))<=tol


def affine_matrix(x):
    m=vector(x,16)
    require(all(abs(m[i])<=1e-5 for i in (3,7,11)) and abs(m[15]-1)<=1e-5,'invalid affine row')
    a,b,c=m[:3],m[4:7],m[8:11]
    det=(a[0]*(b[1]*c[2]-b[2]*c[1])-a[1]*(b[0]*c[2]-b[2]*c[0])+a[2]*(b[0]*c[1]-b[1]*c[0]))
    lengths=(norm(a),norm(b),norm(c))
    # Match native affine guard; do not silently map a reviewed sole to an
    # ankle with a finite but singular or arbitrarily collapsed basis.
    require(min(lengths)>1e-4 and abs(det)>.01*math.prod(lengths),'singular presented ankle basis')
    return m


def transform(m,p):
    return [sum(m[c*4+r]*p[c] for c in range(3))+m[12+r] for r in range(3)]


def multiply(a,b):
    return [sum(a[k*4+r]*b[c*4+k] for k in range(4)) for c in range(4) for r in range(4)]


def f32(x):
    return struct.unpack('<f',struct.pack('<f',x))[0]


def optional_phase_weight(phase,weight):
    if phase is None or weight is None:
        require(phase is None and weight is None,'partial absent motion sample')
        return False
    require(number(phase) and 0<=phase<1 and number(weight) and 0<=weight<=1.000001,'invalid live/exposed motion sample')
    return True


def phase_progress(window,phase):
    if phase is None:return None
    require(number(phase) and 0<=phase<1,'invalid displayed/live phase')
    begin,end,fade=map(f32,window)
    length=f32(end-begin);progress=f32(f32(phase)-begin)
    if length<0:length=f32(length+1.)
    if progress<0:progress=f32(progress+1.)
    # Match native single-precision half-open phase ownership at boundaries.
    return progress if progress<length else None


def validate_contract(contract):
    require(type(contract) is dict,'invalid reviewed contract')
    for k in ('project_sha256','character_sha256','move_sha256','material_sha256'):
        require(valid_digest(contract[k]),f'invalid {k}')
    require(type(contract['side']) is int and contract['side'] in (0,1),'invalid side')
    require(type(contract['ankle_name']) is str and contract['ankle_name'] and type(contract['ankle_node']) is int and contract['ankle_node']>=0,'invalid actual named ankle')
    w=vector(contract['window'],3); length=(w[1]-w[0])%1
    require(0<=w[0]<1 and 0<=w[1]<1 and 0<w[2]<=length*.5,'invalid signed stance window')
    pivot=contract['contact_pivot']
    require(type(pivot) is dict and set(pivot)=={'version','coordinate_space','sole_material','move_sha256','heel_flat_toe_local_m','stance_keys'},'unexpected pivot schema')
    require(type(pivot['version']) is int and pivot['version']==1 and pivot['coordinate_space']=='ankle_rest_local_m','unsupported pivot schema')
    require(pivot['move_sha256']==contract['move_sha256'],'pivot Move hash mismatch')
    require(type(pivot['sole_material']) is str and 0<len(pivot['sole_material'])<=256,'invalid signed sole material')
    landmarks=pivot['heel_flat_toe_local_m'];require(type(landmarks) is dict and set(landmarks)=={'heel','flat','toe'},'missing signed landmarks')
    points=[vector(landmarks[k],3) for k in ('heel','flat','toe')]
    require(all(norm(p)<=.4 for p in points) and all(norm(subtract(a,b))>=.015 for a,b in zip(points,points[1:])),'invalid signed landmarks')
    keys=pivot['stance_keys'];require(type(keys) is list and 3<=len(keys)<=32,'invalid signed stance keys')
    for k in keys:vector(k,2)
    require(keys[0]==[0,0] and keys[-1]==[1,2] and any(k[1]==1 for k in keys),'invalid reviewed heel-flat-toe endpoints')
    for a,b in zip(keys,keys[1:]):require(0<=a[0]<b[0]<=1 and 0<=a[1]<=b[1]<=2,'invalid signed keys ordering')
    return contract


def sample_local(contract,phase):
    progress=phase_progress(contract['window'],phase)
    if progress is None:return None
    w=list(map(f32,contract['window'])); length=f32(w[1]-w[0]); length=f32(length+1.) if length<0 else length; t=f32(progress/length)
    p=contract['contact_pivot']; keys=p['stance_keys']; blend=2.
    for a,b in zip(keys,keys[1:]):
        if t<=b[0]:
            blend=a[1]+(b[1]-a[1])*min(1.,max(0.,(t-a[0])/(b[0]-a[0])));break
    low=0 if blend<1 else 1
    points=[p['heel_flat_toe_local_m'][k] for k in ('heel','flat','toe')]
    return [x+(y-x)*(blend-low) for x,y in zip(points[low],points[low+1])]


def equivalent_signed_json(a,b):
    # Native records float32 material/phase/landmark values. Independent
    # source approval is the signed descriptor and exact raw asset/Move SHA;
    # compare decoded numeric contract within float serialization precision.
    if number(a) and number(b):return abs(a-b)<=PHASE_TOLERANCE
    if type(a)!=type(b):return False
    if type(a) is dict:return set(a)==set(b) and all(equivalent_signed_json(a[k],b[k]) for k in a)
    if type(a) is list:return len(a)==len(b) and all(equivalent_signed_json(x,y) for x,y in zip(a,b))
    return a==b


def local_file(base,raw):
    require(type(raw) is str and raw and '\\' not in raw,'nonportable signed asset path')
    rel=Path(raw)
    require(not rel.is_absolute() and '..' not in rel.parts and ':' not in raw,'signed asset path escaped Project')
    root=base.resolve(); p=(root/rel).resolve(strict=True)
    require(p.is_relative_to(root) and p.is_file(),'signed asset escaped Project')
    return p


def signed_contracts(project):
    raw=project.read_bytes();d=strict_json(raw);base=project.parent
    actor=d['character']; require(actor['binding']=='player','reviewed rolling gate requires signed bound player')
    loc=actor['locomotion']; move=loc['move']; move_sha=digest_file(local_file(base,move['path']))
    require(move_sha==move['sha256'],'signed Move bytes mismatch')
    manifest=local_file(base,actor['asset_manifest']);runtime=strict_json(manifest.read_text())['runtime']
    glb=local_file(manifest.parent,runtime['entry']);char_sha=digest_file(glb)
    require(char_sha==runtime['sha256'],'signed runtime character bytes mismatch')
    material=actor['material_profile']; material_sha=digest_file(local_file(base,material['path']))
    require(material_sha==material['sha256'],'signed material bytes mismatch')
    # The current original loader preserves glTF node order. Resolve the
    # reviewed named ankle by actual signed runtime GLB source node identity.
    with glb.open('rb') as f:
        hdr=f.read(20);require(len(hdr)==20,'short signed runtime GLB header')
        magic,version,total,size,kind=struct.unpack('<4sIIII',hdr)
        require(magic==b'glTF' and version==2 and total==glb.stat().st_size and kind==0x4e4f534a and 0<size<=total-20,'invalid signed runtime GLB JSON')
        nodes=strict_json(f.read(size).decode('utf-8'))['nodes']
    out={}
    for side,name in enumerate(('left','right')):
        chain=loc['walk_support'][name]
        require('contact_pivot' in chain and 'contact_offset_m' not in chain,'not an explicit reviewed rolling pair')
        require(number(chain['max_correction_m']) and 0<chain['max_correction_m']<=.08 and
                number(chain.get('max_planted_slip_mps')) and .06<=chain['max_planted_slip_mps']<=.12 and
                number(chain.get('max_support_edge_slip_mps')) and .24<=chain['max_support_edge_slip_mps']<=.6,'reviewed correction/slip caps exceeded')
        ankle_name=chain['nodes'][-1];ids=[i for i,n in enumerate(nodes) if n.get('name')==ankle_name]
        require(len(ids)==1,'reviewed named ankle absent/ambiguous in signed GLB')
        contract={'side':side,'project_sha256':sha_bytes(raw),'character_sha256':char_sha,'move_sha256':move_sha,'material_sha256':material_sha,
                  'ankle_name':ankle_name,'ankle_node':ids[0],'window':chain['phase'],'contact_pivot':chain['contact_pivot']}
        out[side]=validate_contract(contract)
    return out


def parse_log(lines):
    contract={}; samples=[];summary=None
    for line in lines:
        if line.startswith('ReviewedSoleContract,'):
            require(summary is None and not samples,'late reviewed contract')
            d=strict_json(line.split(',',1)[1]); validate_contract(d);side=d['side']
            require(d['schema']=='fate.native.reviewed-sole-contract.v1' and d['actor']=='primary','wrong reviewed contract provenance')
            markers=d['landmark_vertices']
            require(type(markers) is list and len(markers)==3 and all(type(m) is list and len(m)==2 and all(type(i) is int and i>=0 for i in m) for m in markers) and len(set(map(tuple,markers)))==3,'invalid actual distinct indexed sole markers')
            require(side not in contract,'duplicate reviewed sole contract');contract[side]=d
        elif line.startswith('ReviewedSolePivot,'):
            require(set(contract)=={0,1} and summary is None,'reviewed contract pair must precede samples')
            samples.append(strict_json(line.split(',',1)[1]))
        elif line.startswith('ReviewedSoleTraceSummary,'):
            require(summary is None,'duplicate trace summary')
            summary=strict_json(line.split(',',1)[1])
            require(summary=={'frames':FRAME_COUNT,'submitted_frames':FRAME_COUNT,'rows':FRAME_COUNT*2,'complete':True} and type(summary['complete']) is bool,'incomplete trace summary')
    require(set(contract)=={0,1},'missing exact reviewed sole pair')
    require(contract[0]['project_sha256']==contract[1]['project_sha256'] and contract[0]['character_sha256']==contract[1]['character_sha256'] and contract[0]['material_sha256']==contract[1]['material_sha256'] and contract[0]['move_sha256']==contract[1]['move_sha256'] and contract[0]['ankle_node']!=contract[1]['ankle_node'],'inconsistent reviewed sole pair identity')
    require(len(samples)==FRAME_COUNT*2 and summary is not None,'missing reviewed sole frame rows or summary')
    return contract,samples


def active_status(row,c):
    for key in ('grounded','sprint_applied','turn_step_active','hitstop','discontinuity','eligible','published','applied','support_evaluated'):
        require_bool(row[key])
    for key in ('live_state','shown_state','motion_state'):
        require((key!='motion_state' and row[key] is None) or (type(row[key]) is int and 0<=row[key]<=3),f'invalid {key}')
    live_sample=optional_phase_weight(row['live_phase'],row['live_weight'])
    shown_sample=optional_phase_weight(row['shown_phase'],row['shown_weight'])
    require(live_sample==(row['live_state'] is not None) and shown_sample==(row['shown_state'] is not None),'partial absent state')
    require(number(row['display_dt']) and number(row['speed']) and row['speed']>=0,'invalid actual timing/speed')
    vector(row['actor_feet'],3)
    live=phase_progress(c['window'],row['live_phase']); shown=phase_progress(c['window'],row['shown_phase'])
    eligible=(row['grounded'] and not row['sprint_applied'] and not row['turn_step_active'] and not row['hitstop']
              and live_sample and shown_sample and row['live_state']==row['shown_state']==row['motion_state']==1
              and f32(row['live_weight'])>=f32(.95) and f32(row['shown_weight'])>=f32(.95))
    require(row['eligible']==eligible,'logged eligibility differs from actual state contract')
    if eligible:require(0<row['display_dt']<=f32(.05),'eligible actual rolling timing invalid')
    active=eligible and not row['discontinuity'] and live is not None and shown is not None
    if active:require(row['support_evaluated'],'eligible actual rolling stance was not evaluated')
    if not active:require(not row['applied'],'inactive/air/invalid phase had rolling correction')
    return active,live,shown


def evaluate(contracts,samples):
    """Compute all pair metrics independent of solver/anchor and applied flag.

    Structural invalidity raises immediately. Physical errors are retained in
    a complete metric receipt and fail the actual CLI. Test synthetic rows
    use this function directly and never label a synthetic result actual.
    """
    require(set(contracts)=={0,1},'missing signed contract pair')
    require(len(samples)==FRAME_COUNT*2,'missing presented rows')
    for c in contracts.values():validate_contract(c)
    processed={}; previous={}; stats={s:{'active_frames':0,'core_pairs':0,'edge_pairs':0,'vertical_error_max_m':0.,'core_slip_max_m':0.,'edge_slip_max_m':0.,'raw_adjacent_max_m':0.,'migration_max_m':0.,'observed_unapplied_active_frames':0,'held_exposures':0,'changed_local_pairs':0,'failures':[]} for s in (0,1)}
    for ordinal,row in enumerate(samples):
        frame,side=divmod(ordinal,2)
        require(type(row['frame']) is int and type(row['side']) is int and (row['frame'],row['side'])==(frame,side),'duplicate/missing/reordered final presented rows')
        require(row['schema']=='fate.native.reviewed-sole-pivot.v1' and row['actor']=='primary','wrong reviewed sample provenance')
        c=contracts[side]; st=stats[side]; mat=affine_matrix(row['world_ankle_matrix']); active,live,shown=active_status(row,c)
        actor=affine_matrix(row['actor_model']);ankle=affine_matrix(row['ankle_pose'])
        require(all(abs(a-b)<=COORD_TOLERANCE_M for a,b in zip(mat,multiply(actor,ankle))),'world ankle disagrees with actual actor model and presented pose')
        marks=row['published_landmarks_world']
        require(type(marks) is list and len(marks)==3,'missing actual indexed sole evidence')
        for m,k in zip(marks,('heel','flat','toe')):
            require(same_vector(vector(m,3),transform(mat,c['contact_pivot']['heel_flat_toe_local_m'][k]),.000512),'actual indexed sole marker disagrees with reviewed affine')
        require(type(row['pose_revision']) is int and row['pose_revision']>=0,'invalid actual renderer revision')
        if side:
            first=processed[(frame,0)]
            for k in ('live_phase','shown_phase','live_weight','shown_weight','live_state','shown_state','motion_state','grounded','sprint_applied','turn_step_active','hitstop','published','discontinuity','eligible','pose_revision'):
                require(row[k]==first[k],f'cross-foot inconsistent {k}')
        processed[(frame,side)]=row
        prev=previous.get(side)
        if prev:require(row['pose_revision']>=prev['row']['pose_revision'],'decreasing actual renderer revision')
        if prev and not row['published']:
            old=prev['row']
            require(all(row[k]==old[k] for k in ('shown_phase','shown_weight','shown_state')),'held exposure phase/weight/state changed without publication')
            st['held_exposures']+=1
        if row['published']:
            require(equivalent_signed_json(row['shown_phase'],row['live_phase']) and equivalent_signed_json(row['shown_weight'],row['live_weight']) and row['shown_state']==row['live_state'],'published exposure not from live sampled phase/weight/state')
        local=None;world=None
        if active:
            local=sample_local(c,row['shown_phase']); require(local is not None,'active shown phase failed signed pivot selection')
            require(same_vector(vector(row['contact_local'],3),local),'actual trace pivot disagrees with signed shown phase')
            world=transform(mat,local)
            require(same_vector(vector(row['contact_world'],3),world),'actual point disagrees with final world ankle transform')
            require(number(row['ground_y']),'active contact lacks actual ground surface measurement')
            normal=vector(row['ground_normal'],3); require(.99<=norm(normal)<=1.01 and normal[1]>.5,'active ground surface normal invalid/unwalkable')
            st['active_frames']+=1
            if not row['applied']:st['observed_unapplied_active_frames']+=1
            vertical=abs(world[1]-row['ground_y']);st['vertical_error_max_m']=max(st['vertical_error_max_m'],vertical)
            if vertical>VERTICAL_LIMIT_M:st['failures'].append({'frame':frame,'kind':'vertical','error_m':vertical,'limit_m':VERTICAL_LIMIT_M})
            if prev and prev['active']:
                # Since every 60 Hz row is required, two consecutive active
                # samples must refer to the same stance; never discard a
                # wrapped/decreasing support interval as harmless migration.
                require(live+PHASE_TOLERANCE>=prev['live'] and shown+PHASE_TOLERANCE>=prev['shown'],'active displayed/live support phase jumped backward')
                at_current_old=transform(mat,prev['local']);old_world=prev['world'];raw=subtract(world,old_world)
                migration=subtract(world,at_current_old);same_point=subtract(at_current_old,old_world)
                require(same_vector(subtract(raw,migration),same_point),'same-point migration algebra')
                for k,expected in (('previous_contact_local',prev['local']),('previous_contact_world',old_world),
                                   ('previous_local_at_current_world',at_current_old),('same_point_delta',same_point),('pivot_migration',migration)):
                    require(same_vector(vector(row[k],3),expected),'previous-point trace disagrees with actual matrix: '+k)
                st['edge_pairs']+=1
                if norm(subtract(local,prev['local']))>COORD_TOLERANCE_M:st['changed_local_pairs']+=1
                slip=horizontal(same_point)
                st['raw_adjacent_max_m']=max(st['raw_adjacent_max_m'],horizontal(raw));st['migration_max_m']=max(st['migration_max_m'],horizontal(migration));st['edge_slip_max_m']=max(st['edge_slip_max_m'],slip)
                # Preserve original physical gate's 2*fade core margin and
                # strict 3/12mm numbers, now on both live and shown signed phases.
                w=c['window'];margin=2*w[2];length=(w[1]-w[0])%1
                core=all(margin-PHASE_TOLERANCE<=p<=length-margin+PHASE_TOLERANCE for p in (live,shown,prev['live'],prev['shown']))
                if core:st['core_pairs']+=1;st['core_slip_max_m']=max(st['core_slip_max_m'],slip)
                limit=CORE_LIMIT_M if core else EDGE_LIMIT_M
                if slip>limit:st['failures'].append({'frame':frame,'kind':'core-slip' if core else 'edge-slip','error_m':slip,'limit_m':limit})
            else:
                require(all(row[k] is None for k in ('previous_contact_local','previous_contact_world','previous_local_at_current_world','same_point_delta','pivot_migration')),'no preceding active point for migration')
        else:
            require(row['contact_local'] is None and row['contact_world'] is None and row['ground_y'] is None and row['ground_normal'] is None,'inactive sample claims reviewed contact')
            require(all(row[k] is None for k in ('previous_contact_local','previous_contact_world','previous_local_at_current_world','same_point_delta','pivot_migration')),'inactive sample claims migration')
        previous[side]={'row':row,'active':active,'live':live,'shown':shown,'local':local,'world':world}
    for side,st in stats.items():
        require(st['core_pairs']>=MIN_CORE_PAIRS and st['edge_pairs']>=st['core_pairs'],'insufficient actual core/edge exposure coverage')
        require(st['held_exposures']>0 and st['changed_local_pairs']>0,'missing actual rolling or held exposure')
    return {'schema':'fate.native.reviewed-rolling-sole-receipt.v1','frames':FRAME_COUNT,'contact_points_per_frame':2,
            'limits_m':{'core':CORE_LIMIT_M,'edge':EDGE_LIMIT_M,'vertical':VERTICAL_LIMIT_M},'minimum_core_pairs_per_side':MIN_CORE_PAIRS,
            'scope':'actual final reviewed rolling sole transform contact only; not whole-body skin, cloth, raster or artistic acceptance',
            'sides':{'left':stats[0],'right':stats[1]},'reviewed_rolling_contact_pass':not any(st['failures'] for st in stats.values()),'artist_approved':False}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project',type=Path);parser.add_argument('log',type=Path);parser.add_argument('receipt',type=Path)
    a=parser.parse_args();require(not a.receipt.exists(),'receipt path must be new')
    expected=signed_contracts(a.project)
    lines=a.log.read_text().splitlines()
    require(any('Doorless project smoke: 168 runtime frames' in s for s in lines) and 'Fate Native Room GPU bootstrap exited cleanly.' in lines,'actual complete native runtime not verified')
    actual,samples=parse_log(lines)
    require(all(set(actual[s])==set(expected[s])|{'schema','actor','landmark_vertices'} and equivalent_signed_json({k:actual[s][k] for k in expected[s]},expected[s]) for s in (0,1)),'actual reviewed contracts differ from signed Project inputs')
    result=evaluate(expected,samples)
    result['actual_project_sha256']=expected[0]['project_sha256'];result['actual_character_sha256']=expected[0]['character_sha256'];result['actual_move_sha256']=expected[0]['move_sha256'];result['actual_material_sha256']=expected[0]['material_sha256'];result['actual_runtime_log_sha256']=digest_file(a.log)
    a.receipt.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
    require(result['reviewed_rolling_contact_pass'],'actual reviewed rolling contact error exceeds unchanged acceptance budget')


if __name__=='__main__':main()
