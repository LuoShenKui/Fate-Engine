"""Actual separate abstract visible sculpt; source projection, not GPU pixels."""
import sys,stat,json,struct,math
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive
from run_static_inspection_synthetic import invoke

def inventory(p):return {q.name:sha(q.read_bytes()) for q in p.iterdir()}

def triangles(raw):
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);blob=memoryview(raw)[28+n:]
    def stream(accessor,fmt):
        a=d["accessors"][accessor];v=d["bufferViews"][a["bufferView"]]
        return list(struct.iter_unpack(fmt,blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]))
    roles=[]
    for m in d["meshes"]:
        p=m["primitives"][0];vs=stream(p["attributes"]["POSITION"],"<3f");idx=stream(p["indices"],"<I")
        roles.append((vs,[(idx[k][0],idx[k+1][0],idx[k+2][0]) for k in range(0,len(idx),3)]))
    need(len(roles)==3,"actual three opaque role projection streams");return roles

def projection_mask(roles,frame,width,height,side):
    # Actual engine fixed 55-degree vertical projection at standard +/-90
    # orbit. Independent projected opaque union only, not renderer or lighting.
    need(side in (-1,1) and frame["front"]=="+z","exact side camera")
    f=height*.5/math.tan(math.radians(55)*.5);r=frame["radius"];px,py,pz=frame["pivot"]
    mask=bytearray(width*height)
    def project(v):
        x,y,z=v[0]-px,v[1]-py,v[2]-pz;depth=r-side*x
        need(depth>.05,"actual side source depth")
        q=(width*.5-f*side*z/depth,height*.5-f*y/depth)
        need(0<q[0]<width and 0<q[1]<height,"actual projected source in frame")
        return q
    def edge(a,b,x,y):return (b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0])
    for vs,ts in roles:
        q=[project(v) for v in vs]
        for i,j,k in ts:
            a,b,c=q[i],q[j],q[k];area=edge(a,b,*c)
            if area==0:continue
            sign=1 if area>0 else -1
            x0=max(0,math.ceil(min(a[0],b[0],c[0])-.5));x1=min(width-1,math.floor(max(a[0],b[0],c[0])-.5))
            y0=max(0,math.ceil(min(a[1],b[1],c[1])-.5));y1=min(height-1,math.floor(max(a[1],b[1],c[1])-.5))
            for y in range(y0,y1+1):
                for x in range(x0,x1+1):
                    if min(sign*edge(a,b,x+.5,y+.5),sign*edge(b,c,x+.5,y+.5),sign*edge(c,a,x+.5,y+.5))>=0:
                        mask[y*width+x]=1
    return mask

def main():
    need(len(sys.argv)==3,"trusted Blender and fresh fixture root")
    b,o=map(Path,sys.argv[1:]);need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical fixture inputs")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private fixture root")
    h=Path(__file__).resolve().parent;src=o/"source";prep=o/"prepare";pair=o/"comparison"
    need(invoke(b,h/"static_inspection_synthetic_visible_sculpt_blender.py",[src],o/"create.log")==0,"actual separate visible sculpt source")
    si=inventory(src);receipt=json.loads((src/"source-receipt.json").read_bytes());s=src/"visible.blend";q=src/"selection-spec.json"
    need(si[s.name]==receipt["source_sha256"] and si[q.name]==receipt["selection_spec_sha256"],"exact source/spec pins")
    need(invoke(b,h/"static_inspection_sculpt_prepare.py",[s,q,prep,si[q.name]],o/"prepare.log")==0,"actual independent measured request")
    req=prep/"sculpt-request.json";rp=sha(req.read_bytes())
    frame_dir=o/"frame-input";frame_dir.mkdir(mode=0o700);frame=frame_dir/"frame.json"
    fb=canonical({"pivot":[0,0,.02625],"radius":.9,"front":"+z"});exclusive(frame,fb)
    need(invoke(b,h/"static_inspection_sculpt_comparison_child.py",[s,req,pair,rp,frame,sha(fb)],o/"pair.log")==0,"actual protected neutral/posed static comparison")
    marker=pair/"artist-sculpt-comparison.json";mb=marker.read_bytes();m=json.loads(mb);r=json.loads((pair/"sculpt-comparison-receipt.json").read_bytes())
    need(m["source"]["sha256"]==si[s.name] and m["request"]["sha256"]==rp and m["frame_input"]["sha256"]==sha(fb) and r["actual_geometry_protection"]["new_bvh_candidate_identities"]==0 and r["actual_geometry_protection"]["actual_eye_geometry_exact"],"actual strict source comparison")
    n=(pair/"neutral/inspection.glb").read_bytes();p=(pair/"posed/inspection.glb").read_bytes()
    need(sha(n)==m["files"]["neutral/inspection.glb"]["sha256"] and sha(p)==m["files"]["posed/inspection.glb"]["sha256"] and r["actual_pair_proof"]["skin_source_triangles"]==49152,"actual complete closed shell state geometry")
    nr,pr=triangles(n),triangles(p);need(nr[1:]==pr[1:],"actual complete independent eye streams exact")
    # Require actual independently projected newly occupied sample centers in
    # at least one of the fixed side views at BOTH logical and 2x sample grids.
    # No declaration of actual Vulkan visibility or shading.
    support={}
    for side in (-1,1):
        report=[]
        for w,hgt in ((640,480),(1280,960)):
            a=projection_mask(nr,m["frame"],w,hgt,side);z=projection_mask(pr,m["frame"],w,hgt,side)
            report.append({"width":w,"height":hgt,"neutral_covered":sum(a),"posed_covered":sum(z),"new_covered":sum(bool(y and not x) for x,y in zip(a,z,strict=True))})
        support[str(side*90)]=report
    need(any(all(row["new_covered"]>=16 for row in rows) for rows in support.values()),"actual same fixed side projection geometric silhouette support >=16 on both sample grids")
    need(inventory(src)==si and sha(req.read_bytes())==rp and frame.read_bytes()==fb and marker.read_bytes()==mb,"actual source/request/frame/marker unchanged")
    exclusive(o/"actual-visible-source-summary.json",canonical({"comparison_marker_sha256":sha(mb),"actual_projected_geometric_support":support,"geometry_protection":r["actual_geometry_protection"],"actual_pair_proof":r["actual_pair_proof"],"native_verified":False,"gpu_verified":False,"stageable":False,"art_accepted":False}))
    print("ACTUAL ABSTRACT VISIBLE SCULPT PROJECTED SUPPORT",json.dumps(support,sort_keys=True))
if __name__=="__main__":main()
