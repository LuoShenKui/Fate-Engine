#!/usr/bin/env python3
"""Verify reusable normalized-cheek native A/B with exact raw-hash and physics evidence."""
import argparse
import json,math,sys,csv,hashlib
from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np
from verify_street_camera import measure,rows
from verify_street_camera_morph import pixels
from verify_street_cheek_pair import pixel_hashes
from review_shino_cel_material_sequence import LUT
a=argparse.ArgumentParser(description=__doc__)
a.add_argument('project',type=Path);a.add_argument('logs',type=Path);a.add_argument('template_receipt',type=Path);a.add_argument('--prefix',required=True)
v=a.parse_args();root=v.logs;prefix=v.prefix;slots=json.loads(v.template_receipt.read_text())['original_target_slots']
logs={k:(root/f'{prefix}-{k}.log').read_text() for k in ('bound','unbound')}
assert all(v.rstrip().endswith('Fate Native Room GPU bootstrap exited cleanly.') for v in logs.values())
trace={k:[l for l in v.splitlines() if l.startswith(('StreetCamera,','Sole,'))] for k,v in logs.items()}
assert trace['bound']==trace['unbound'] and len(trace['bound'])==336
cfg=[json.loads((v.project/f'{prefix}-{k}.project.json').read_text()) for k in logs]
for c in cfg:c['character'].pop('material_profile')
assert cfg[0]==cfg[1]
hs={k:pixel_hashes(v) for k,v in logs.items()}
res={k:pixels(v,rows(v,'Sole',20),k=='bound') for k,v in logs.items()}
for b,u in zip(hs['bound'],hs['unbound']):assert b[1]==u[0]==u[1]
active={}
for line in logs['bound'].splitlines():
 if line.startswith('StreetCameraMorphWeight,'):
  _,f,primitive,x,y,z,w,slot=line.split(',')
  if float(w)>0:active.setdefault(int(f),set()).add(int(slot))
for f in res['bound']['active_frames']:assert len(active[f])==1
left=[f for f in res['bound']['active_frames'] if active[f]=={slots}]
right=[f for f in res['bound']['active_frames'] if active[f]=={slots+1}]
assert left and right
# Verify all actual raw bytes against emitted SHA, and show peak pixel frames for each side.
imgs={}
for k in logs:
 for col,name in enumerate(('enabled','disabled')):
  with (root/f'{prefix}-{k}'/(name+'.rgba')).open('rb') as f:
   for i,h in enumerate(hs[k],24):
    raw=f.read(640*360*4);assert hashlib.sha256(raw).hexdigest()==h[col]
    if k=='bound':imgs[i,col]=Image.frombytes('RGBA',(640,360),raw).convert('RGB').point(LUT)
   assert not f.read(1)
counts={int(v.split(',')[1]):int(v.split(',')[3]) for v in logs['bound'].splitlines() if v.startswith('StreetCameraMorph,')}
sheet=Image.new('RGB',(1280,2*390),'#252a32');draw=ImageDraw.Draw(sheet)
for row,side in enumerate((left,right)):
 f=max(side,key=lambda v:counts[v])
 for col,index in enumerate((1,0)):
  draw.text((col*640+6,row*390+8),f'{"template disabled" if index else "template enabled"} | frame {f} | native',fill='white')
  sheet.paste(imgs[f,index],(col*640,row*390+30))
sheet.save(root/f'{prefix}-template-actual.jpg',quality=96)
out=dict(exact_camera_grounding_pose_frames=168,samples_per_variant=96,left_visible=left,right_visible=right,neutral_off_hashes_exact=True,raw_hashes_exact=True,
 bound=res['bound'],unbound=res['unbound'],camera_orbit=measure(rows(logs['bound'],'StreetCamera',8),rows(logs['bound'],'Sole',20),moving=True,near=True),artistic_acceptance=False)
(root/f'{prefix}-template-native-receipt.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out))
