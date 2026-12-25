#!/usr/bin/env python3
"""Review original native 720p bow texture-only A/B at identical moving views."""
import argparse,hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw

W,H=1280,720
PREFIX=tuple(x+',' for x in 'StreetCamera StreetExpression Support SupportSolve SpringSupportReproject Gait StreetSecondary StreetSecondaryNode Sole'.split())
def load(d):
    lines=d.with_suffix('.log').read_text().splitlines()
    assert lines[-1]=='Fate Native Room GPU bootstrap exited cleanly.'
    assert 'StreetPoseCaptureSummary,12,1' in lines
    trace=[x for x in lines if x.startswith(PREFIX)]
    result={}
    with (d/'pose.rgba').open('rb') as f:
        for x in lines:
            if not x.startswith('StreetPoseCapture,'):continue
            _,i,sha=x.split(',')
            b=f.read(W*H*4)
            assert hashlib.sha256(b).hexdigest()==sha
            result[int(i)]=np.frombuffer(b,dtype=np.uint8).reshape(H,W,4)
        assert not f.read(1)
    assert len(result)==12
    return trace,result

def srgb(a):
    x=a[:,:,:3].astype(float)/255
    return Image.fromarray(np.rint(np.where(x<=.0031308,x*12.92,1.055*x**(1/2.4)-.055)*255).astype(np.uint8),'RGB')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('reference',type=Path);p.add_argument('satin',type=Path);p.add_argument('muted',type=Path);p.add_argument('output',type=Path);p.add_argument('--third-label',default='muted')
    a=p.parse_args(); data=[load(d) for d in (a.reference,a.satin,a.muted)]
    assert data[0][0]==data[1][0]==data[2][0] and len(data[0][0])>=27000
    samples={}
    for label,v in zip(('satin',a.third_label),data[1:]):
        result=[]
        for i,old in data[0][1].items():
            new=v[1][i];changed=np.any(old!=new,axis=2)
            yy,xx=np.where(changed)
            assert np.array_equal(old[:,:,3],new[:,:,3])
            result.append(dict(frame=i,changed_pixels=int(changed.sum()),bbox=[int(xx.min()),int(yy.min()),int(xx.max()),int(yy.max())] if len(xx) else None))
        assert any(x['changed_pixels']>100 for x in result)
        samples[label]=result
    a.output.mkdir()
    frames=sorted((s for s in samples['satin'] if s['bbox']),key=lambda r:r['changed_pixels'],reverse=True)[:3]
    canvas=Image.new('RGB',(960,3*270),'#20242e');d=ImageDraw.Draw(canvas)
    for row,s in enumerate(frames):
        f=s['frame'];x0,y0,x1,y1=s['bbox']
        cx=(x0+x1)//2;cy=(y0+y1)//2
        box=(max(0,min(W-320,cx-160)),max(0,min(H-240,cy-120)))
        for col,(label,v) in enumerate(zip(('original','satin',a.third_label),data)):
            crop=srgb(v[1][f]).crop((box[0],box[1],box[0]+320,box[1]+240))
            d.text((col*320+5,row*270+5),f'{label} | tick {f} | native crop',fill='white')
            canvas.paste(crop,(col*320,row*270+25))
    canvas.save(a.output/'bow-compare.jpg',quality=96)
    report=dict(same_trace_rows=len(data[0][0]),actual_720p_frames_each=12,unchanged_alpha=True,samples=samples,artistic_acceptance=False)
    (a.output/'receipt.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
if __name__=='__main__':main()
