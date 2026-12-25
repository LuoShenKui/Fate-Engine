#!/usr/bin/env python3
"""Verify one native character demo handoff against archived original-runtime evidence.

This is a technical integration receipt, not an artistic or physical-device approval.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path


def sha_file(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def lines(path):
    rows = path.read_text().splitlines()
    if rows[-1] != 'Fate Native Room GPU bootstrap exited cleanly.':
        raise ValueError(f'{path}: runtime did not exit cleanly')
    return rows


def rows_of(log, name):
    return [s.split(',')[1:] for s in log if s.startswith(name + ',')]


def full_shot(log, raw, expected_sprint):
    log = lines(log)
    dims = rows_of(log, 'StreetPoseCaptureResolution')
    frames = rows_of(log, 'StreetPoseCapture')
    if dims != [['960', '540']] or rows_of(log, 'StreetPoseCaptureSummary') != [['168', '1']]:
        raise ValueError('Expected original native 168-frame repeated capture at 960x540')
    if [int(f[0]) for f in frames] != list(range(168)):
        raise ValueError('Missing or duplicate native raw frame')
    with raw.open('rb') as f:
        for index, digest in frames:
            if hashlib.sha256(f.read(960 * 540 * 4)).hexdigest() != digest:
                raise ValueError(f'Native frame {index} did not reproduce its digest')
        if f.read(1):
            raise ValueError('Unexpected trailing raw frame data')
    camera, face, sole = [rows_of(log, n) for n in ('StreetCamera', 'StreetFaceMotion', 'Sole')]
    if any([int(r[0]) for r in s] != list(range(168)) for s in (camera, face, sole)):
        raise ValueError('Incomplete original physical or presentation trace')
    angles = [math.atan2(float(r[2])-float(r[5]), float(r[4])-float(r[7])) for r in camera]
    rotation = sum(abs(math.remainder(b-a,2*math.pi)) for a,b in zip(angles, angles[1:]))
    if math.degrees(rotation) < 360:
        raise ValueError('Shot does not actually orbit all sides of the character')
    pubs = sum(int(r[1]) for r in face)
    if pubs != 34:
        raise ValueError(f'Unexpected authored 12 Hz pose publication count: {pubs}')
    if [int(r[0]) for r in sole if r[2] == '0'] != list(range(5)):
        raise ValueError('Unexpected loss of grounding after the original five-tick spawn settle')
    # A moving shot cannot be substituted with a static beauty render.
    root_positions = [(float(r[5]), float(r[7])) for r in sole]
    travel = sum(math.dist(a,b) for a,b in zip(root_positions,root_positions[1:]))
    if expected_sprint and travel < 1:
        raise ValueError('Moving proof is static')
    if not expected_sprint and travel > .04:
        raise ValueError(f'Idle proof unexpectedly translates: {travel}')
    return dict(native_frames=168, raw_sha_verified=168, camera_degrees=math.degrees(rotation),
                authored_pose_publications=pubs, held_frames=168-pubs,
                player_travel_m=travel, raw_sha256=sha_file(raw)), log


SHOTS = (('body_sprint','npr43-independent-eye-ink',True),
         ('idle_eye','acceptance-idle-eye',False),
         ('sprint_low','acceptance-sprint-low',True),
         ('mood_eye','acceptance-mood-eye',True))


def verify_shot_receipt(root, name, prefix, moving, runtime_hash, receipt_path):
    log_path=root/(prefix+'.log')
    receipt=json.loads(receipt_path.read_text())
    if (receipt['shot']!=name or receipt['runtime_sha256']!=runtime_hash
            or receipt['native_log_sha256']!=sha_file(log_path)
            or receipt['result']['raw_sha_verified']!=168
            or receipt['result']['native_frames']!=168 or receipt['actual_raw_bytes_verified'] is not True):
        raise ValueError(f'Archived shot receipt does not bind the original native log: {name}')
    return receipt['result'],lines(log_path)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('evidence', type=Path)
    p.add_argument('runtime', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--shot-only',choices=[x[0] for x in SHOTS],
                   help='Verify one actual full native raw capture before archiving')
    p.add_argument('--receipts-dir',type=Path,
                   help='Reassemble previously individually verified, immutable shot receipts and matching native logs; default validates all raw bytes directly')
    a=p.parse_args()
    if a.shot_only and a.receipts_dir:
        p.error('Individual shot verification always requires its native raw bytes')
    r=a.evidence
    runtime_hash=sha_file(a.runtime)
    if a.output.exists():
        raise FileExistsError(a.output)
    if a.shot_only:
        name,prefix,moving=next(x for x in SHOTS if x[0]==a.shot_only)
        result,_=full_shot(r/(prefix+'.log'),r/prefix/'pose.rgba',moving)
        a.output.write_text(json.dumps(dict(shot=name,runtime_sha256=runtime_hash,
            native_log_sha256=sha_file(r/(prefix+'.log')),result=result,
            actual_raw_bytes_verified=True,artistic_accepted=False),indent=2)+'\n')
        print(a.output)
        return
    result={}
    logs={}
    for name,prefix,moving in SHOTS:
        if a.receipts_dir:
            result[name],logs[name]=verify_shot_receipt(r,name,prefix,moving,runtime_hash,
                                                       a.receipts_dir/(name+'.json'))
        else:
            result[name],logs[name]=full_shot(r/(prefix+'.log'),r/prefix/'pose.rgba',moving)
    clip_modes=[s for s in logs['mood_eye'] if s.startswith('Scene mood: ')]
    if clip_modes != ['Scene mood: sunny-afternoon','Scene mood: sunset-backlight',
                      'Scene mood: oppressive-overcast','Scene mood: extreme-dramatic','Scene mood: base']:
        raise ValueError('Actual movie did not cycle all four authored moods and restore')
    phys=lambda log: [s for s in log if s.startswith(('StreetFaceMotion,','Sole,','StreetSecondaryNode,'))]
    if phys(logs['body_sprint']) != phys(logs['sprint_low']) or phys(logs['body_sprint']) != phys(logs['mood_eye']):
        raise ValueError('Camera or mood changed actual sprint simulation or pose')
    f10=json.loads((r/'npr43-independent-f10/report.json').read_text())
    if not (f10['camera_root_and_grounding_exact'] and f10['pixels_restored_on_first_frame_back']==96
            and f10['frames_per_run']==168 and min(f10['same_tick_changed_pixels'])>32
            and f10['runtime_sha256']==sha_file(a.runtime)):
        raise ValueError('Integrated F10 receipt is not the selected runtime')
    eye=json.loads((r/'npr43-independent-eye-ink-receipt.json').read_text())
    if eye['package_closure']!=49 or eye['raw_sha_verified']!=168 or eye['exact_pose_camera_expression_trace_rows']!=27218:
        raise ValueError('Missing selected independent package evidence')
    wall_dir=r/'npr43-eye-wall-corrected'
    wall=json.loads((wall_dir/'receipt.json').read_text())
    motion_wall=json.loads((wall_dir/'distinct-sprint-expression-receipt.json').read_text())
    if (wall['runtime_sha256']!=runtime_hash or wall['gate_frames']!=[28,32,36] or
            wall['wall_x']!=1.1 or motion_wall['runtime_sha256']!=runtime_hash or
            motion_wall['actual_shared_facial_publication_clock'] is not True or
            motion_wall['distinct_expression_observed'] is not True):
        raise ValueError('Missing current selected character wall/motion proof')
    for action in ('walk','sprint'):
        c=wall['cases'][action]
        g=c['exposed_blocked_away_pixels']
        if (c['physical_camera_frames_per_case']!=168 or c['face_samples_per_case']!=24 or
                c['facial_records_per_case']!=168 or c['reappears_frame']!=44 or
                c['reappears_pixels']<=0 or set(g)!={'28','32','36'} or
                any(not (a>0 and b==0 and a==c) for a,b,c in g.values())):
            raise ValueError(f'Missing strict positive/blocked/reappeared face coverage: {action}')
    if a.output.exists():
        raise FileExistsError(a.output)
    a.output.write_text(json.dumps(dict(runtime_sha256=sha_file(a.runtime),
        shots=result, from_individually_verified_receipts=bool(a.receipts_dir), f10=f10, integrated_package=eye, face_wall=wall, face_wall_motion=motion_wall, physical_hardware_accepted=False,
        artistic_accepted=False, product_accepted=False),indent=2)+'\n')
    print(a.output)


if __name__=='__main__':
    main()
