"""Private optional output, only after the actual UI and audit fixture gates."""
import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
import zlib

from native_project_v2_dcc_precision_fixture import flat, diff, EPS


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def validate_destination(out,repo):
    if not out.is_absolute() or out.parent.resolve(strict=True)!=out.parent or not out.parent.is_dir():
        raise ValueError('capture destination requires a real absolute parent')
    if out.exists() or out.is_symlink() or out.name in ('','.','..') or out.is_relative_to(repo.resolve()):
        raise ValueError('capture destination must be fresh and outside source repository')


def png(raw,w,h,flip=False,linear=False):
    """No image reconstruction: only exact scanline order/known sRGB transfer."""
    assert len(raw)==w*h*4
    if linear:
        lut=bytes(round(255*(v*12.92 if v<=.0031308 else 1.055*v**(1/2.4)-.055)) for v in (n/255 for n in range(256)))
        pixels=bytearray(raw)
        # Preserve alpha and exact channels; raw evidence is separately retained.
        pixels[0::4]=pixels[0::4].translate(lut)
        pixels[1::4]=pixels[1::4].translate(lut)
        pixels[2::4]=pixels[2::4].translate(lut)
        raw=bytes(pixels)
    stride=w*4
    order=range(h-1,-1,-1) if flip else range(h)
    data=b''.join(b'\0'+raw[y*stride:(y+1)*stride] for y in order)
    def chunk(kind,payload):
        return struct.pack('>I',len(payload))+kind+payload+struct.pack('>I',zlib.crc32(kind+payload)&0xffffffff)
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+
        chunk(b'sRGB',b'\0')+chunk(b'IDAT',zlib.compress(data,6))+chunk(b'IEND',b''))


def publish_capture(staged,out,audit,rig,native_log):
    # Caller reached this only AFTER all existing actual UI and audit
    # positive/negative/cold/relocation/no-mutation gates completed.
    # The raw source log must be the actual completed native UI run,
    # not a later successful legacy capability probe.
    assert isinstance(native_log,bytes) and b'Actual SDL/Vulkan generic Creator:' in native_log, 'capture native UI stdout missing completion witness'
    assert b'Legacy v1 decode passed' not in native_log, 'capture stdout belongs to a legacy probe'
    assert out.is_absolute() and out.parent.resolve(strict=True)==out.parent
    names=['bind-front','key1-oblique']
    rawfiles={f'{n}-{suffix}' for n in names for suffix in ('stage.rgba','gui.rgba','pose.f32le')}
    assert set(p.name for p in staged.iterdir())==rawfiles|{'frames.tsv'}
    assert all(p.is_file() and not p.is_symlink() for p in staged.iterdir())
    rows=(staged/'frames.tsv').read_text().splitlines();assert len(rows)==2
    frames=[]
    for i,text in enumerate(rows):
        row=text.split('\t');assert len(row)==19 and row[0]==names[i]
        name=row[0];key=int(row[1]);seconds=float(row[2]);w,h,flip,covered,matched,foreground=map(int,row[3:9])
        numeric=list(map(float,row[9:]));assert all(math.isfinite(v) for v in numeric)
        assert key==(-1 if i==0 else 0) and seconds==0 and 0<w<=1280 and 0<h<=800 and flip in (0,1)
        assert covered>50 and matched*100>=covered*95 and foreground>100
        eye,target,rect=numeric[:3],numeric[3:6],numeric[6:]
        assert rect[0]<rect[2] and rect[1]<rect[3] and math.dist(eye,target)>.05
        stage=(staged/f'{name}-stage.rgba').read_bytes();gui=(staged/f'{name}-gui.rgba').read_bytes()
        pose=(staged/f'{name}-pose.f32le').read_bytes()
        assert len(stage)==w*h*4 and len(gui)==1440*900*4 and len(pose)==20*16*4
        values=struct.unpack('<320f',pose)
        observed=[list(values[k:k+16]) for k in range(0,320,16)]
        expected=[flat(x) for x in rig.world({'tracks':[]},0)] if key<0 else audit['samples'][0]['pose']
        assert all(diff(a,b)<=EPS for a,b in zip(observed,expected,strict=True))
        if key>=0:
            assert pose==struct.pack('<320f',*(v for m in expected for v in m)), 'actual key raw pose differs from verified audit'
        stage_png=png(stage,w,h,bool(flip),linear=True)
        gui_png=png(gui,1440,900,bool(flip),linear=False)
        (staged/f'{name}-stage.png').write_bytes(stage_png)
        (staged/f'{name}-gui.png').write_bytes(gui_png)
        frames.append({'name':name,'reviewed_key_index':None if key<0 else key,'seconds':None if key<0 else seconds,
            'eye':eye,'target':target,'panel_rect':rect,'origin_bottom_left':bool(flip),
            'stage_size':[w,h],'gui_size':[1440,900],'stage_linear_rgba_sha256':sha(stage),'gui_encoded_rgba_sha256':sha(gui),
            'actual_pose_f32le_sha256':sha(pose),'stage_display_png_sha256':sha(stage_png),'gui_png_sha256':sha(gui_png),
            'gui_transfer_pixels_checked':covered,'gui_transfer_pixels_matched':matched,'actual_stage_foreground_pixels':foreground})
    assert frames[0]['eye']!=frames[1]['eye']
    source={k:audit[k] for k in ('project_sha256','manifest_sha256','glb_sha256','motion_sha256','material_sha256','dependency_sha256')}
    source.update({k:audit['rig_semantics'][k] for k in ('wrapper_sha256','plan_sha256')})
    receipt={'kind':'fate.native.generic-creator.actual-ui-capture.v1','source':source,'frames':frames,
        'renderer':'Vulkan offscreen / native SDL input and actual ImGui composite',
        'native_test_stdout_sha256':sha(native_log),'all_fixture_gates_passed':True,
        'scope':'Technical generic rig read-only inspection; no production admission, art approval or hardware performance claim',
        'raw_transfer':'stage linear RGBA8, composite already encoded RGBA8; PNGs preserve native pixels with documented row orientation/transfer'}
    (staged/'capture-receipt.json').write_text(json.dumps(receipt,sort_keys=True,indent=2)+'\n')
    # Exclusive final directory; no replacement of an existing file/dir.
    # Publish only after full successful native + Python acceptance, receipt
    # last. On copy failure remove only the directory/files created here.
    out.mkdir(exist_ok=False)
    try:
        for file in sorted(staged.iterdir(),key=lambda p:p.name=='capture-receipt.json'):
            with file.open('rb') as src,(out/file.name).open('xb') as dst:shutil.copyfileobj(src,dst)
            assert sha((out/file.name).read_bytes())==sha(file.read_bytes())
    except Exception:
        shutil.rmtree(out);raise
    print(json.dumps({'capture_receipt_sha256':sha((out/'capture-receipt.json').read_bytes()),'frames':frames},sort_keys=True))
