"""Independent actual GLB eyelid aperture/depth checks, no visual acceptance."""
import argparse
import json
from pathlib import Path
import sys
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB,expect
from migrate_original_full_head_expressions import primitive,stream


def geom(g,name):
    _,_,m,p=primitive(g,name)
    v=np.array(stream(g,p["attributes"]["POSITION"])[2])
    ix=np.array(stream(g,p["indices"])[2],dtype=int).reshape(-1,3)
    d=np.zeros_like(v)
    if p.get("targets"):
        idx=m["extras"]["targetNames"].index("FATE_EXP_Blink")
        d=np.array(stream(g,p["targets"][idx]["POSITION"])[2])
    return v,ix,d


def projected_area(v,ix):
    t=v[ix]
    a=t[:,1,:2]-t[:,0,:2];b=t[:,2,:2]-t[:,0,:2]
    return (a[:,0]*b[:,1]-a[:,1]*b[:,0])*.5


def depth_at(points,v,ix):
    t=v[ix];a=t[:,0,:2];u=t[:,1,:2]-a;w=t[:,2,:2]-a
    denom=u[:,0]*w[:,1]-u[:,1]*w[:,0]
    valid=np.abs(denom)>1e-12
    expect(valid.any(),"Original iris lacks projected triangles")
    a,u,w,t,denom=a[valid],u[valid],w[valid],t[valid],denom[valid]
    # Vectorized actual triangle-depth lookup of every original generator
    # barycentric coverage sample; choose front-most matching original iris.
    z=points[:,None,:2]-a[None,:,:]
    r=(z[:,:,0]*w[:,1]-z[:,:,1]*w[:,0])/denom
    s=(u[:,0]*z[:,:,1]-u[:,1]*z[:,:,0])/denom
    inside=(r>=-1e-5)&(s>=-1e-5)&(r+s<=1.00001)
    expect(inside.any(axis=1).all(),"Historical lid coverage sample outside actual original iris")
    depth=(1-r-s)*t[:,0,2]+r*t[:,1,2]+s*t[:,2,2]
    return np.where(inside,depth,-np.inf).max(axis=1)


def verify(raw):
    g=GLB(raw)
    probes=np.array([[1/3,1/3,1/3],[.5,.25,.25],[.25,.5,.25],[.25,.25,.5]])
    result={}
    for side in ("L","R"):
        iris,ix,_=geom(g,"Fate_Eye_Surface_"+side)
        iris_area=float(np.abs(projected_area(iris,ix)).sum())
        expect(iris_area>1e-5,"Actual original iris area invalid")
        lids=[geom(g,"Fate_EyelidSkin_"+part+"_"+side) for part in ("Upper","Lower")]
        states=[]
        for k in range(9):
            w=k/8;area=0.;margin=1.;count=0
            for v,f,d in lids:
                pose=v+w*d;areas=projected_area(pose,f)
                expect((areas>0).all(),"Historical eyelid projected triangle reversal")
                area+=float(areas.sum())
                samples=np.einsum("pk,fkc->fpc",probes,pose[f]).reshape(-1,3)
                depth=depth_at(samples,iris,ix)
                margin=min(margin,float((samples[:,2]-depth).min()));count+=len(samples)
            ratio=area/iris_area
            expect(abs(ratio-(.1+.9*w))<1e-4,"Historical original lid coverage changed")
            expect(margin>=.000248,"Historical lid sweep penetrates actual original iris or lost original clearance")
            states.append({"blink":w,"coverage_ratio":ratio,"minimum_iris_clearance_m":margin,"samples":count})
        result[side]=states
    return {"schema":1,"kind":"original_full_head_actual_aperture_contact_proof","eyelid_iris":result,
            "expression_art_accepted":False,"visual_accepted":False}


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("glb",type=Path);p.add_argument("receipt",type=Path);a=p.parse_args()
    out=verify(a.glb.read_bytes())
    with a.receipt.open("x") as f:f.write(json.dumps(out,indent=2)+"\n")
    print(json.dumps(out,indent=2))
