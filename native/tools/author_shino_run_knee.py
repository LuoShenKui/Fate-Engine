#!/usr/bin/env python3
"""Create a signed, non-destructive knee flex candidate for the reviewed CC0 Shino run.

This is a rig-specific animation authoring aid, not a general IK or arbitrary rig
solver. Each changed key's adjacent interpolation intervals must remain outside
the authored stance and fade window. Native garment/pose acceptance is separate.
"""
import argparse
import copy
import hashlib
import json
import math
import struct
from pathlib import Path
import numpy as np

MODEL_SHA = '6c0b4292fc960c1cae395299897fb8a31078a1673b41700e07be3a67d93e8291'
MOVE_SHA = '6c25f657b27930354884abd57c409b1db0d7443c27ca927f1c2e63f36134c254'


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def encode(o):
    return (json.dumps(o, indent=2) + '\n').encode()


def under(root, ref):
    p = (root / ref).resolve(strict=True)
    if not p.is_relative_to(root):
        raise ValueError('Dependency outside source Project')
    return p


def author(source, output, cap):
    if cap not in (112, 122):
        raise ValueError('Only the measured 112/122 candidates are supported')
    source = source.resolve(strict=True)
    root = source.parent
    if output.parent.resolve(strict=True) != root or not output.name.endswith('.project.json'):
        raise ValueError('New Project descriptor must be in source Project')
    prefix = output.name.removesuffix('.project.json')
    motion_out = root / (prefix + '.move.motion.json')
    receipt_out = root / (prefix + '.receipt.json')
    if any(x.exists() or x.is_symlink() for x in (output, motion_out, receipt_out)):
        raise FileExistsError('Preserve prior source and candidate files')
    raw_project = source.read_bytes()
    project = json.loads(raw_project)
    loc = project['character']['locomotion']
    manifest = under(root, project['character']['asset_manifest'])
    raw_manifest = manifest.read_bytes()
    m = json.loads(raw_manifest)
    model = under(root, manifest.parent / m['runtime']['entry'])
    raw_model = model.read_bytes()
    if m['license']['id'] != 'CC0-1.0' or sha(raw_model) != m['runtime']['sha256'] or sha(raw_model) != MODEL_SHA:
        raise ValueError('Requires pinned CC0 Shino waist-fit rig')
    length = struct.unpack_from('<I', raw_model, 12)[0]
    rig = json.loads(raw_model[20:20+length])
    nodes = rig['nodes']
    human = {x['bone']: x['node'] for x in rig['extensions']['VRM']['humanoid']['humanBones']}
    move = under(root, loc['move']['path'])
    raw_move = move.read_bytes()
    if sha(raw_move) != MOVE_SHA or sha(raw_move) != loc['move']['sha256']:
        raise ValueError('Requires pinned original reviewed run motion')
    old = json.loads(raw_move)
    clip = copy.deepcopy(old)
    change = {}
    for side in ('left', 'right'):
        name = nodes[human[side+'LowerLeg']]['name']
        if nodes[human[side+'LowerLeg']].get('rotation', [0,0,0,1]) != [0,0,0,1]:
            raise ValueError('Unexpected lower-leg bind orientation')
        track = next(t for t in clip['tracks'] if t['node'] == name)
        window = loc['walk_support'][side]['phase']
        if len(window) != 3 or not 0 <= window[0] < window[1] <= 1 or not 0 <= window[2] < .1:
            raise ValueError('Invalid stance window')
        duration = clip['duration_seconds']
        keys = track['rotation_xyzw']
        modified = []
        for i, key in enumerate(keys):
            q = np.array(key[1:], dtype=float)
            if len(q) != 4 or not np.isfinite(q).all() or abs(np.linalg.norm(q)-1.) > 1e-5:
                raise ValueError('Invalid unit quaternion')
            angle = 2*math.degrees(math.acos(min(1., abs(q[3]))))
            if angle <= 90.:
                continue
            phase = key[0] / duration
            left = keys[max(0,i-1)][0] / duration
            right = keys[min(len(keys)-1,i+1)][0] / duration
            if not (right < window[0]-window[2] or left > window[1]+window[2]):
                raise ValueError('Affected interpolation interval intersects protected stance')
            if not (q[0] < 0 and q[3] > 0 and abs(q[1])+abs(q[2]) < .001):
                raise ValueError('Knee is not the reviewed hinge')
            axis = q[:3] / np.linalg.norm(q[:3])
            corrected = 90. + (cap-90.)*math.tanh((angle-90.)/(cap-90.))
            rad = math.radians(corrected*.5)
            key[1:] = [float(v) for v in [*(axis*math.sin(rad)), math.cos(rad)]]
            modified.append([i,phase,angle,corrected])
        if not modified:
            raise ValueError('No qualifying swing keys')
        change[name] = modified
    if any(a != b for a,b in zip(old['tracks'],clip['tracks']) if a['node'] not in change):
        raise ValueError('Unexpected non-knee track change')
    raw = encode(clip)
    loc['move'] = {'path': motion_out.name, 'sha256':sha(raw)}
    receipt = dict(source_model_sha256=MODEL_SHA,source_move_sha256=MOVE_SHA,
                   new_move_sha256=sha(raw),cap_degrees=cap,changed_keys=change,
                   all_other_tracks_retained=True,protected_stance_interpolation_untouched=True,
                   artist_acceptance=False)
    if any(p.read_bytes()!=prior for p,prior in ((source,raw_project),(manifest,raw_manifest),(model,raw_model),(move,raw_move))):
        raise ValueError('Source changed during authoring')
    created=[]
    try:
        for p,v in ((motion_out,raw),(output,encode(project)),(receipt_out,encode(receipt))):
            with p.open('xb') as f:
                created.append(p)
                f.write(v)
    except Exception:
        for p in reversed(created):
            p.unlink()
        raise
    return receipt


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--cap',type=int,choices=(112,122),default=122)
    args=parser.parse_args()
    print(json.dumps(author(args.source,args.output,args.cap),indent=2))
