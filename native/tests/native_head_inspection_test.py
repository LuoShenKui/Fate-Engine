#!/usr/bin/env python3
"""Opt-in actual NativeLookCapture Head360 review of signed original fixtures.

Tests fixed camera/pose/metadata and original files unchanged, not artistic
quality. Requires existing signed original source & candidate Projects.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess

ANGLES=(0,45,90,135,180,-135,-90,-45)
DIM=(640,480)

def sha(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
    return h.hexdigest()

def snapshot(root):
    files={}
    for p in root.rglob('*'):
        if p.is_symlink():raise ValueError('Fixture contains symlink')
        if p.is_file():files[p.relative_to(root).as_posix()]=sha(p)
    return files

def finite_close(a,b,eps=2e-5):
    return math.isfinite(a) and math.isfinite(b) and abs(a-b)<=eps

def verify(out):
    manifest=out/'look-review.json';data=json.loads(manifest.read_text())
    assert data['schema']=='fate.native.head-inspection.v1' and data['capture_mode']=='head360_bind_pose'
    assert data['renderer']=='Vulkan offscreen' and data['project_modified'] is False and data['visual_accepted'] is False
    pose=data['pose'];frame=data['framing'];anchor=data['anchor_node']
    assert isinstance(anchor,str) and anchor and pose['kind']=='bind' and pose['matrix_count']>0
    assert pose['sample_seconds'] is None and pose['expression']=='neutral' and not pose['animation_advanced'] and not pose['physics_advanced']
    assert len(pose['matrices_sha256'])==64 and frame['crop']=='none' and frame['resolution']==list(DIM)
    assert frame['horizontal_radius_m']==.55 or finite_close(frame['horizontal_radius_m'],.55)
    assert finite_close(frame['vertical_fov_degrees'],55) and finite_close(frame['near_m'],.05) and finite_close(frame['far_m'],120)
    target=frame['camera_target'];radius=frame['horizontal_radius_m'];front=-1 if frame['faces_negative_z'] else 1
    groups={};files=set()
    for image in data['images']:
        f=image['file'];assert f not in files and Path(f).name==f
        files.add(f);p=out/f
        assert p.is_file() and not p.is_symlink() and sha(p)==image['sha256']
        header=p.read_bytes()[:24]
        assert header[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',header[16:24])==DIM
        assert image['camera_target']==target and image['pose_matrices_sha256']==pose['matrices_sha256'] and image['pixels']==list(DIM)
        a=image['azimuth_degrees'];assert a in ANGLES
        x,y,z=image['camera_eye'];theta=math.radians(a)
        assert finite_close(x,target[0]+radius*math.sin(theta))
        assert finite_close(y,target[1]+frame['eye_offset_y_m'])
        assert finite_close(z,target[2]+front*radius*math.cos(theta))
        assert finite_close(math.hypot(x-target[0],z-target[2]),radius)
        assert len(image['linear_rgba_sha256'])==64 and image['preset_sha256'] and image['ramp_sha256']
        groups.setdefault(image['profile'],[]).append(image)
    assert groups and set(p.name for p in out.iterdir())==files|{'look-review.json'}
    for profile,views in groups.items():
        assert tuple(x['azimuth_degrees'] for x in views)==ANGLES,profile
        assert len({(x['preset_sha256'],x['ramp_sha256'],x['viewport_samples']) for x in views})==1
        assert len({x['linear_rgba_sha256'] for x in views})==8, 'Identical or absent orbit views'
    return data

def compare(a,b):
    for k in ('character_sha256','scene_sha256','recipe_sha256','identity_sha256','anchor_node','anchor_node_index','pose','framing'):
        assert a[k]==b[k],k
    assert a['material_sha256']!=b['material_sha256'], 'Expected reviewed candidate revision'
    assert len(a['images'])==len(b['images'])
    differences={}
    for x,y in zip(a['images'],b['images']):
        for k in ('profile','azimuth_degrees','camera_eye','camera_target','pose_matrices_sha256','preset_sha256','ramp_sha256',
                  'viewport_samples','pixels','scene_key_light','actor_key_light','actor_key_space'):
            assert x[k]==y[k],k
        differences[x['profile']]=differences.get(x['profile'],0)+(x['linear_rgba_sha256']!=y['linear_rgba_sha256'])
    assert any(differences.values()),'Reviewed material revision has no visible pixels'
    return differences

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('runtime',type=Path);p.add_argument('source',type=Path);p.add_argument('candidate',type=Path);p.add_argument('output',type=Path)
    args=p.parse_args();runtime=args.runtime.resolve(strict=True);source=args.source.resolve(strict=True);candidate=args.candidate.resolve(strict=True);out=args.output.resolve()
    assert source!=candidate and not out.exists() and not out.is_relative_to(source.parent) and not out.is_relative_to(candidate.parent)
    before_a=snapshot(source.parent);before_b=snapshot(candidate.parent);out.mkdir()
    for project,dest in ((source,out/'source'),(candidate,out/'candidate')):
        subprocess.run([runtime,'--capture-head-360',project,dest],check=True,timeout=240)
    a=verify(out/'source');b=verify(out/'candidate');differences=compare(a,b)
    # The exact original input closures are unmodified; occupied output refused.
    r=subprocess.run([runtime,'--capture-head-360',source,out/'source'],capture_output=True,timeout=45)
    assert r.returncode!=0 and verify(out/'source')==a
    assert before_a==snapshot(source.parent) and before_b==snapshot(candidate.parent)
    print('Actual native head 360 source/candidate:',len(a['images']),'+',len(b['images']),
          'images; matching camera/pose metadata; changed views by profile:',differences)

if __name__=='__main__':main()
