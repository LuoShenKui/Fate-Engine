"""Read-only actual original GLB UV occupancy for artist shared mask decisions.
No geometry/texture output; exact aggregate coverage on finite texel centre grid.
"""
import argparse,struct,json,hashlib
from pathlib import Path
import numpy as np
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def glb(p):
    data=Path(p).read_bytes();magic,ver,length=struct.unpack_from("<III",data);assert magic==0x46546c67 and ver==2 and length==len(data)
    n,t=struct.unpack_from("<II",data,12);assert t==0x4e4f534a
    d=json.loads(data[20:20+n]);bn,bt=struct.unpack_from("<II",data,20+n);assert bt==0x004e4942
    return d,memoryview(data)[28+n:28+n+bn]
def access(d,b,i):
    a=d["accessors"][i];v=d["bufferViews"][a["bufferView"]]
    need=(a["type"]=="SCALAR"or a["type"]=="VEC2") and "sparse" not in a;assert need
    typ={5121:"u1",5123:"<u2",5125:"<u4",5126:"<f4"}[a["componentType"]];dt=np.dtype(typ);count=a["count"];cols=1 if a["type"]=="SCALAR"else 2
    off=v.get("byteOffset",0)+a.get("byteOffset",0);stride=v.get("byteStride",cols*dt.itemsize)
    return np.ndarray((count,cols),dtype=dt,buffer=b,offset=off,strides=(stride,dt.itemsize)).copy()
def coverage(uv,tri,n=512):
    uv=uv.astype(np.float64);assert np.isfinite(uv).all()
    accum=np.zeros((n,n),dtype=np.uint32);signed=[];out=0
    for ids in tri:
        v=uv[ids];a,b,c=v;ab=b-a;ac=c-a;cross=ab[0]*ac[1]-ab[1]*ac[0]
        signed.append(cross*.5)
        if np.any(v<0)or np.any(v>1):out+=1
        if abs(cross)<1e-12:continue
        low=np.maximum(0,np.ceil(v.min(0)*n-.5).astype(int));high=np.minimum(n-1,np.floor(v.max(0)*n-.5).astype(int))
        if np.any(high<low):continue
        xs=(np.arange(low[0],high[0]+1)+.5)/n;ys=(np.arange(low[1],high[1]+1)+.5)/n
        X,Y=np.meshgrid(xs,ys);dx=X-a[0];dy=Y-a[1]
        u=(dx*ac[1]-dy*ac[0])/cross;w=(ab[0]*dy-ab[1]*dx)/cross
        # Interior only avoids counting duplicated adjacent UV edges as overlap;
        # exact coincident interior from separate layers really counts.
        inside=(u>1e-10)&(w>1e-10)&(u+w<1-1e-10)
        accum[low[1]:high[1]+1,low[0]:high[0]+1]+=inside
    z=np.asarray(signed);used=accum>0;count=int(used.sum())
    return {"uv_min":uv.min(0).tolist(),"uv_max":uv.max(0).tolist(),"triangles":len(tri),"degenerate_uv_triangles":int((abs(z)<1e-12).sum()),"out_of_unit_triangle_count":out,"absolute_uv_triangle_area_sum":float(abs(z).sum()),"texel_centers_covered":count,"unit_atlas_fraction":count/(n*n),"covered_texels_with_multiple_triangle_interiors":int((accum>1).sum()),"max_triangle_interior_multiplicity":int(accum.max()),"mean_triangle_interior_multiplicity":float(accum[used].mean())if count else 0},used
def main():
    ap=argparse.ArgumentParser();ap.add_argument("cooked_glb",type=Path);ap.add_argument("material_json",type=Path);ap.add_argument("fringe_source",type=Path);ap.add_argument("wrap_source",type=Path);ap.add_argument("output",type=Path);a=ap.parse_args()
    d,b=glb(a.cooked_glb);mp=json.loads(a.material_json.read_text())["materials"];names=("Fate_Hair_BackSideShell_Study","Fate_Hair_AsymmetricFringe_Study","Fate_Eye_Surface_L","Fate_Eye_Surface_R","Fate_Hair_Cap_Original")
    n=512;results={};masks={}
    for name in names:
        node=next(x for x in d["nodes"]if x.get("name")==name);mesh=d["meshes"][node["mesh"]];assert len(mesh["primitives"])==1
        p=mesh["primitives"][0];assert p.get("mode",4)==4
        uv=access(d,b,p["attributes"]["TEXCOORD_0"]);ix=access(d,b,p["indices"]).ravel().reshape(-1,3);stats,mask=coverage(uv,ix,n)
        material=d["materials"][p["material"]];m=material["name"];profile=mp[m]
        tex=material["pbrMetallicRoughness"].get("baseColorTexture")
        stats.update({"vertices":len(uv),"material":m,"material_semantic":profile.get("semantic"),"alpha_mode":material.get("alphaMode","OPAQUE"),"has_base_texture":tex is not None,"signed_eye_catchlight_present":"eye_catchlight"in profile,"signed_hair_band_present":"hair_band"in profile,"eye_catchlight_source_eligible":profile.get("semantic")=="Eye"and material.get("alphaMode","OPAQUE")=="BLEND"and tex is not None,"uv0_stream_sha256":hashlib.sha256(uv.tobytes()).hexdigest()})
        results[name]=stats;masks[name]=mask
    pairs={}
    for a1,a2 in ((names[0],names[1]),(names[2],names[3])):
        x,y=masks[a1],masks[a2];both=(x&y).sum();un=(x|y).sum()
        pairs[a1+" + "+a2]={"both":int(both),"union":int(un),"overlap_fraction_of_union":float(both/un),"overlap_fraction_of_first":float(both/x.sum()),"overlap_fraction_of_second":float(both/y.sum())}
    f=json.loads(a.fringe_source.read_text());w=json.loads(a.wrap_source.read_text())
    doc={"kind":"actual_f02_shared_uv_occupancy_artist_diagnostic","glb_sha256":sha(a.cooked_glb),"material_sha256":sha(a.material_json),"fringe_cage_sha256":sha(a.fringe_source),"wrap_cage_sha256":sha(a.wrap_source),"texel_grid":[n,n],"sample_rule":"triangle strict interior at UV texel centers, finite-grid occupancy diagnostic only; no exact continuous overlap claim, adjacent edges excluded",
      "mesh_statistics":results,"paired_atlas_overlap":pairs,"artist_fringe_islands":[{"name":x["name"],"u":x["uv_u"],"v":x["uv_v"]}for x in f["panels"]],
      "artist_wrap_clump_island_count":len(w["clump_uv_islands"]),"artist_wrap_clump_island_ranges":[{"u":x["u"],"v":x["v"]}for x in w["clump_uv_islands"]],
      "interpretation":"Existing shared HairBase repeated atlas can demonstrate repeating scalar band response only; not per-lock independent pigment. Actual Eye material OPAQUE default not eligible for positive native eye_catchlight; explicit real reviewed blended Eye overlay remains separate. No texture, geometry, signature or artistic approval created."}
    with a.output.open("x")as o:json.dump(doc,o,indent=2)
if __name__=="__main__":main()
