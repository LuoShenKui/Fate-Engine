#!/usr/bin/env python3
"""Compare actual 1x and 2x native SDL/Vulkan windows at four resizes.

Unlike the historical clear-sky fixture, the authored street fills the
corners. Use whole image flat interior regions from the matching 1x frame
as the transfer control, excluding player and UI. No fixed rendered color
or GPU performance is inferred from a different scene.
"""
import argparse,json,os,subprocess,time
from pathlib import Path
from hashlib import sha256
import numpy as np
from PIL import Image

SIZES=((1280,720),(800,450),(1000,600),(1280,720))

def capture(exe,project,out,resolved=False):
    out.mkdir()
    before=sha256(project.read_bytes()).hexdigest()
    env=dict(os.environ,SDL_VIDEODRIVER='x11',LP_NUM_THREADS='1')
    with (out/'window.log').open('w') as log:
        p=subprocess.Popen(['stdbuf','-oL','-eL',str(exe),'--view-project',str(project)],cwd=out,stdout=log,stderr=subprocess.STDOUT,env=env)
        try:
            for _ in range(80):
                r=subprocess.run(['xdotool','search','--all','--pid',str(p.pid),'--onlyvisible','--name','Fate Native Room'],capture_output=True,text=True)
                ids=r.stdout.split()
                if r.returncode==0 and len(ids)==1:win=ids[0];break
                if p.poll() is not None:raise RuntimeError('Runtime exited before window')
                time.sleep(.25)
            else:raise RuntimeError('Native window not found')
            frames=[]
            required_sizes={}
            for i,(w,h) in enumerate(SIZES):
                if i:subprocess.run(['xdotool','windowsize','--sync',win,str(w),str(h)],check=True,timeout=10)
                dest=out/f'{i}-{w}x{h}.png'
                if resolved:
                    expected=f'Native runtime 2x linear resolve active: {w}x{h}'
                    required_sizes[expected]=required_sizes.get(expected,0)+1
                    for _ in range(80):
                        if (out/'window.log').read_text().count(expected)>=required_sizes[expected]:break
                        if p.poll() is not None:raise RuntimeError('Runtime exited during resize')
                        time.sleep(.25)
                    else:raise RuntimeError(f'No actual resolved frame at {w}x{h}')
                # Window manager may resize before the renderer presents its first
                # new swap-chain frame, especially with CPU Vulkan.
                time.sleep(4.0)
                for _ in range(12):
                    subprocess.run(['import','-window',win,str(dest)],check=True,timeout=15)
                    with Image.open(dest) as img:
                        a=np.asarray(img.convert('RGB'))
                    if a.shape==(h,w,3) and a.std()>5 and np.any(a[-8:]>10):break
                    time.sleep(.5)
                else:raise RuntimeError(f'Invalid native capture {w}x{h}')
                frames.append(a.copy())
        finally:
            p.terminate()
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:p.kill();p.wait()
    assert sha256(project.read_bytes()).hexdigest()==before
    return frames

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('runtime',type=Path);p.add_argument('control',type=Path);p.add_argument('supersampled',type=Path);p.add_argument('output',type=Path)
    a=p.parse_args();exe,base,aa,out=[v.resolve() for v in (a.runtime,a.control,a.supersampled,a.output)]
    out.mkdir()
    old,new=capture(exe,base,out/'control'),capture(exe,aa,out/'2x',True)
    assert 'Native runtime 2x linear resolve active' not in (out/'control/window.log').read_text()
    assert 'Native runtime 2x linear resolve active: 1280x720' in (out/'2x/window.log').read_text()
    results=[]
    for i,(x,y) in enumerate(zip(old,new)):
        h,w=x.shape[:2]; flat=np.ones((h-10,w-10),dtype=bool)
        center=x[5:-5,5:-5].astype(np.int16);center2=y[5:-5,5:-5].astype(np.int16)
        # An AA raster can reveal texture detail hidden from 1x quantization.
        # Independently require constant interior in BOTH images; no selecting
        # on their absolute agreement, only spatial uniformity.
        for dy in (0,2,5,8,10):
            for dx in (0,2,5,8,10):
                flat &= np.max(np.abs(x[dy:dy+h-10,dx:dx+w-10].astype(np.int16)-center),axis=2)<=1
                flat &= np.max(np.abs(y[dy:dy+h-10,dx:dx+w-10].astype(np.int16)-center2),axis=2)<=1
        yy,xx=np.mgrid[5:h-5,5:w-5]
        flat &= ((xx<w*.35)|(xx>w*.65)) & (yy>h*.15) & (yy<h*.85)
        diff=np.max(np.abs(center2-center),axis=2)
        n=int(flat.sum());match=int((flat&(diff<=2)).sum())
        assert n>1000 and match==n,(i,n,match,float(np.median(diff[flat])))
        results.append(dict(size=[w,h],flat_interior_samples=n,within_two_bytes=match,fraction=match/n,median_error=float(np.median(diff[flat])),control_sha256=sha256((out/'control'/f'{i}-{w}x{h}.png').read_bytes()).hexdigest(),resolve_sha256=sha256((out/'2x'/f'{i}-{w}x{h}.png').read_bytes()).hexdigest()))
    result=dict(renderer='virtual X11 Vulkan',actual_native_window=True,linear_transfer_preserved=True,stages=results)
    (out/'receipt.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))
if __name__=='__main__':main()
