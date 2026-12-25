#!/usr/bin/env python3
"""Validate the opt-in presentation-aligned cloth route against its prior native trace.

This fixture verifier deliberately does not classify pixel aesthetics. The
baseline supplies exact noncloth runtime/pose/support/actor trace records;
the candidate must pass all measured cloth surface and collision gates.
The engine's accepted outer-layer flag includes the exact no-new-body-pair
test; the trace also measures pair counts and both mesh quality bounds.
"""
import argparse
import hashlib
import json
from pathlib import Path


NON_CLOTH = (
    'NativeParallelActorPrepare', 'AdditionalActorRoute',
    'AdditionalActorSupportPose', 'AdditionalActorExposure', 'StreetCamera',
    'Gait', 'Sole', 'Support', 'SupportSolve', 'StreetGarmentHem',
    'StreetSecondaryNode', 'StreetHandGarmentContact', 'StreetAdaptivePose',
    'StreetExtraSwingPublication', 'StreetExtraStopPublication',
    'StreetExtraStartPublication', 'StreetExtraSupportPublication',
    'StreetAdaptiveState', 'StreetSwingRear', 'StreetFaceMotion',
    'StreetExpression', 'StreetArtPoseScale', 'StreetArtPoseReject',
)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def rows(lines, key):
    return [x.split(',') for x in lines if x.startswith(key + ',')]


def validate(baseline, candidate, frames, captures, rgba=None):
    before=baseline.read_text().splitlines()
    after=candidate.read_text().splitlines()
    require(before[-1] == after[-1] == 'Fate Native Room GPU bootstrap exited cleanly.',
            'A native run did not complete')
    for key in NON_CLOTH:
        require(rows(before, key) == rows(after, key), 'Noncloth trace differs: ' + key)

    cloth=rows(after, 'StreetJoltCloth')
    base_cloth=rows(before, 'StreetJoltCloth')
    require(len(cloth) == len(base_cloth) == frames, 'Wrong physical frame count')
    require(all(len(r)==11 for r in cloth), 'Malformed physical trace')
    require([r[:4] for r in cloth] == [r[:4] for r in base_cloth], 'Physical cadence differs')
    require([int(r[1]) for r in cloth] == list(range(frames)), 'Frame identities differ')
    require(int(cloth[-1][2]) == 2*frames, 'Expected 120Hz cloth at a 60Hz route')
    require(all(float(r[4]) <= .002 and float(r[6]) < .5 and float(r[8]) < .5
                and int(r[10]) in (64,128) for r in cloth), 'Cloth pin/cage/map bound failed')
    pairs=rows(after,'StreetGarmentContact')
    require(len(pairs)==frames and all(int(r[3])==0 for r in pairs), 'Residual body contacts')
    inner=rows(after,'StreetGarmentLayer')
    outer=rows(after,'StreetGarmentOuter')
    require(len(inner)==len(outer)==frames, 'Both audited layers must cover every frame')
    require(all(len(r)==18 and r[-1]=='1' and all(int(r[i])==0 for i in (4,6,8,12,13))
                and float(r[11])<.5 for r in inner), 'Inner signed geometry gate failed')
    require(all(len(r)==10 and r[-1]=='1' and float(r[3])<=.040001
                and int(r[5])<=int(r[4]) and float(r[6])<.5
                and int(r[7])==int(r[8])==0 for r in outer), 'Outer signed geometry gate failed')
    pose=rows(after,'StreetClothCollisionPose')
    require(len(pose)==frames and all(len(r)==5 for r in pose), 'Collision-pose audit missing')
    require(sum(int(r[2]) for r in pose)==frames, 'Unexpected deferred tick total')
    require('HandGarmentSurfaceAudit,'+str(frames)+',0,1' in after, 'Hand garment audit failed')
    pic=rows(after,'StreetPoseCapture')
    require(len(pic)==captures, 'Capture count differs')
    digest=None
    if rgba is not None:
        frame_bytes=1280*720*4
        require(rgba.stat().st_size==captures*frame_bytes, 'Raw frame byte count')
        h=hashlib.sha256()
        with rgba.open('rb') as f:
            for x in pic:
                frame=f.read(frame_bytes)
                require(hashlib.sha256(frame).hexdigest()==x[2], 'Raw frame hash differs')
                h.update(frame)
        digest=h.hexdigest()
    return {'schema':1,'frames':frames,'physical_steps':int(cloth[-1][2]),
            'noncloth_trace_exact':True,'all_signed_layer_gates':True,
            'capture_count':captures,'raw_sha256':digest,
            'max_cage_strain':max(float(r[6]) for r in cloth),
            'max_mapped_strain':max(float(r[8]) for r in cloth),
            'max_pin_error':max(float(r[4]) for r in cloth),
            'max_inner_strain':max(float(r[11]) for r in inner),
            'max_outer_strain':max(float(r[6]) for r in outer),
            'max_collision_pose_translation_delta_m':max(float(r[3]) for r in pose),
            'peak_body_correction_m':max(float(r[5]) for r in pairs),
            'residual_inner_body_pairs':0,'residual_inner_outer_pairs':0,
            'new_outer_body_pairs':0}


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--baseline',type=Path,required=True)
    cli.add_argument('--candidate',type=Path,required=True)
    cli.add_argument('--frames',type=int,default=168)
    cli.add_argument('--captures',type=int,default=12)
    cli.add_argument('--rgba',type=Path)
    cli.add_argument('--receipt',type=Path,required=True)
    a=cli.parse_args()
    require(a.frames>0 and a.captures>0,'Invalid frame/capture count')
    result=validate(a.baseline,a.candidate,a.frames,a.captures,a.rgba)
    a.receipt.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':
    main()
