from pathlib import Path
import hashlib,importlib.util,tempfile
from PIL import Image
module=Path(__file__).resolve().parents[1]/'tools/export_native_display_evidence.py'
spec=importlib.util.spec_from_file_location('display',module);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
assert m.LUT[0]==0 and m.LUT[255]==255 and m.LUT[128]==188 and m.LUT[38]==108
with tempfile.TemporaryDirectory() as d:
 p=Path(d);raw=bytes([0,38,128,17,255,0,0,254]);dark=bytes([0,0,0,0,0,0,0,255]);f=p/'pose.rgba';f.write_bytes(raw+dark)
 l=p/'log';l.write_text('StreetPoseCaptureResolution,2,1\nStreetPoseCapture,7,'+m.sha(raw)+'\nStreetPoseCapture,8,'+m.sha(dark)+'\n')
 result=m.export(l,f,p/'display');assert result['alpha_unchanged'] and len(result['frames'])==2
 with Image.open(p/'display/7-display-srgb.png') as im:
  assert im.info['srgb']==0 and im.tobytes()==bytes([0,108,188,17,255,0,0,254])
 with Image.open(p/'display/8-display-srgb.png') as im:assert im.tobytes()==dark
 assert f.read_bytes()==raw+dark
 # A display-encoded PNG cannot be mistakenly re-encoded as original raw.
 src=p/'png';src.mkdir();Image.frombytes('RGBA',(2,1),m.display_rgba(raw)).save(src/'7.png')
 try:m.export(l,src,p/'rejected',[7])
 except ValueError:pass
 else:raise AssertionError('Rejected input accepted')
 assert not (p/'rejected').exists()
 # Even a selected subset checks every raw digest before publication.
 f.write_bytes(raw+bytes([1])+dark[1:])
 try:m.export(l,f,p/'bad',[7])
 except ValueError:pass
 else:raise AssertionError('Corrupt unselected raw frame accepted')
 assert not (p/'bad').exists()
print('Display evidence: transfer, alpha, total darkness, native SHA and atomic malformed/double-encoded rejection passed.')
