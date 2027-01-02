"""Cold disposable evaluated-key static snapshot. Never applies or saves source."""
import bpy,sys,json
from pathlib import Path
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import canonical,sha,need,reserve_output,exclusive
from static_inspection_sculpt_request import read_request
from static_inspection_child import measure_request,static_inventory,snapshot,parent_mask
from static_inspection_export import export,SCHEMA
from static_inspection_raw_check import raw_check

def shape_key(skin,q,editable_raw_faces):
    """Only ordinary single relative linear key, no animation, drivers or masks."""
    k=skin.data.shape_keys
    need(k is not None and len(bpy.data.shape_keys)==1 and bpy.data.shape_keys[0]==k
         and k.library is None and k.override_library is None and not k.animation_data
         and k.use_relative and len(k.key_blocks)==2,"exact local simple relative-key stack")
    a,b=k.key_blocks
    need(a.name=="Basis" and b.name==q["name"] and k.reference_key==a
         and b.relative_key==a and not a.vertex_group and not b.vertex_group
         and not a.mute and not b.mute and b.value==q["weight"]
         and not skin.show_only_shape_key and not skin.vertex_groups
         and not skin.use_shape_key_edit_mode and skin.mode=="OBJECT",
         "exact saved named key, active weight, ordinary unmasked evaluation")
    n=len(skin.data.vertices);need(len(a.data)==len(b.data)==n,"actual complete key coordinates")
    x=np.empty(3*n,np.float32);y=np.empty_like(x);a.data.foreach_get("co",x);b.data.foreach_get("co",y)
    need(np.all(np.isfinite(x)) and np.all(np.isfinite(y)) and np.any(x!=y)
         and (q.get("coordinates_sha256") is None or sha(y.astype("<f4",copy=False).tobytes())==q["coordinates_sha256"]),
         "actual authored relative-key coordinate pin")
    raw=np.empty_like(x);skin.data.vertices.foreach_get("co",raw)
    need(np.array_equal(raw,x),"actual raw mesh is exact Basis")
    editable=set(editable_raw_faces)
    need(0<len(editable)<len(skin.data.polygons) and all(0<=i<len(skin.data.polygons) for i in editable),"actual editable raw face subset and protected complement")
    protected=sorted({int(v) for p in skin.data.polygons if p.index not in editable for v in p.vertices})
    need(protected and np.array_equal(x.reshape(-1,3)[protected],y.reshape(-1,3)[protected]),"actual Basis/key raw protected complement vertices incl shared boundary exact")
    return k,b,sha(y.astype("<f4",copy=False).tobytes())

def world(snap):
    a,m,_=snap;return [tuple(m@Vector(v)) for v in a[0].reshape(-1,3)]

def contact_sets(snapshots,*,triangle_limit=500000):
    """Conservative BVH overlap candidates, not a signed-distance/contact solver."""
    need(sum(len(s[0][4]) for s in snapshots)<=triangle_limit,"bounded full evaluated contact inventory before BVH construction")
    v=[world(s) for s in snapshots];t=[s[0][4].tolist() for s in snapshots]
    trees=[BVHTree.FromPolygons(a,b,all_triangles=True,epsilon=0) for a,b in zip(v,t,strict=True)]
    result={};materialized=0
    for i in range(3):
        for j in range(i,3):
            # Blender materializes overlap before returning; this limit is a
            # retained candidate budget, not a hard allocation guarantee.
            pairs=trees[i].overlap(trees[j]);materialized+=len(pairs)
            need(materialized<=5000000,"bounded aggregate materialized BVH candidates")
            if i==j:
                result[i,j]={tuple(sorted((a,b))) for a,b in pairs if a!=b and set(t[i][a]).isdisjoint(t[i][b])}
            else:result[i,j]=set(pairs)
    return result

def compare(neutral,posed,protected,*,triangle_limit=500000):
    """Stable actual indexed topology, exact protected corners and eyes."""
    for i,(a,b) in enumerate(zip(neutral,posed,strict=True)):
        x,m,_=a;y,n,_=b
        need(m==n and all(np.array_equal(x[j],y[j]) for j in (1,2,4,5,6,7)),"same evaluated transforms/UV/index topology")
        if i:need(all(np.array_equal(p,q) for p,q in zip(x,y,strict=True)),"both independent eyes exact")
    a=neutral[0][0];b=posed[0][0]
    v=a[0].reshape(-1,3);w=b[0].reshape(-1,3);t=a[4]
    pv=np.unique(t[protected].reshape(-1));pl=np.unique(a[5][protected].reshape(-1))
    need(len(pv)>0 and np.array_equal(v[pv],w[pv]) and
         np.array_equal(a[3].reshape(-1,3)[pl],b[3].reshape(-1,3)[pl]),
         "all protected evaluated vertex positions/corner normals exact")
    changed=np.any(v!=w,axis=1);need(np.any(changed),"actual positive evaluated deformation")
    x=v[t];y=w[t];p=np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0]);q=np.cross(y[:,1]-y[:,0],y[:,2]-y[:,0])
    need(np.all(np.isfinite(p)) and np.all(np.isfinite(q)) and np.all(np.einsum("ij,ij->i",p,p)>1e-24)
         and np.all(np.einsum("ij,ij->i",q,q)>1e-24) and np.all(np.einsum("ij,ij->i",p,q)>0),
         "actual nondegenerate orientation-preserving evaluated triangles")
    n=contact_sets(neutral,triangle_limit=triangle_limit);c=contact_sets(posed,triangle_limit=triangle_limit)
    need(all(c[k]<=n[k] for k in n),"no new conservative nonadjacent BVH overlap candidate identities")
    return {"changed_skin_vertices":int(changed.sum()),"protected_skin_vertices":len(pv),
            "protected_skin_corners":len(pl),"actual_eye_geometry_exact":True,
            "neutral_bvh_candidate_counts":[len(n[k]) for k in n],
            "posed_bvh_candidate_counts":[len(c[k]) for k in n],
            "new_bvh_candidate_identities":0}

def capture_pair(source,request,out,rp):
    """Private shared disposable acquisition; only callers choose output format."""
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory noautoexec")
    r=read_request(source,request,rp);reserve_output(source,request,out)
    need(bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)=={"FINISHED"} and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual pinned cold open")
    scene=static_inventory(r["posed_roles"]);objs=[scene.objects[o["object"]] for o in r["posed_roles"]];skin=objs[0]
    need(len(skin.modifiers)==1 and skin.modifiers[0].type=="MULTIRES" and skin.modifiers[0].levels==2,"saved supported L2 source; no modifier change")
    k,key,_=shape_key(skin,r["relative_key"],r["editable_raw_faces"]);weight=key.value
    selected=r["skin_raw_faces"];editable=set(r["editable_raw_faces"])
    protected_raw=sorted(set(range(len(skin.data.polygons)))-editable)
    def measure(expected):
        rows,surfaces,images,ids=measure_request(expected,selected,True,_validated_shape_keys=k)
        need(rows==expected,"actual independent exact evaluated source pins")
        return rows,surfaces,images,ids,[snapshot(o) for o in objs],parent_mask(skin,protected_raw)
    posed=measure(r["posed_roles"])
    try:
        key.value=0;bpy.context.view_layer.update();neutral=measure(r["neutral_roles"])
    finally:
        key.value=weight;bpy.context.view_layer.update()
    shape_key(skin,r["relative_key"],r["editable_raw_faces"])
    restored=[snapshot(o) for o in objs]
    need(all(a[1]==b[1] and all(np.array_equal(x,y) for x,y in zip(a[0],b[0],strict=True)) for a,b in zip(posed[4],restored,strict=True)),"exact actual posed state after restoring saved weight")
    need(posed[3]==neutral[3] and posed[5]==neutral[5] and posed[2]==neutral[2],"exact selected/protected lineage and pigments")
    proof=compare(neutral[4],posed[4],posed[5])
    return r,neutral,posed,proof

def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==4,"explicit source/request/fresh output/request pin")
    source,request,out=map(Path,args[:3]);rp=args[3]
    r,neutral,posed,proof=capture_pair(source,request,out,rp)
    rows,surfaces,images,ids=posed[:4]
    mask={"schema":"fate.static-inspection.explicit-l2-mask.v1","source_sha256":r["source_sha256"],"evaluated_l2_sha256":rows[0]["evaluated_sha256"],"skin_triangles":ids}
    w={"schema":SCHEMA,"source_sha256":r["source_sha256"],"mask_sha256":sha(canonical(mask)),"evaluated_l2_sha256":rows[0]["evaluated_sha256"],"surfaces":surfaces}
    raw,receipt=export(w,mask,images)
    exclusive(out/"selection.json",canonical(mask));exclusive(out/"measured.json",canonical(w));exclusive(out/"inspection.glb",raw)
    actual=(out/"inspection.glb").read_bytes();wb=(out/"measured.json").read_bytes()
    need(actual==raw and sha(actual)==receipt["glb_sha256"] and wb==canonical(w) and (out/"selection.json").read_bytes()==canonical(mask),"actual disk static snapshot closure")
    independent=raw_check(actual,json.loads(wb),images)
    need(read_request(source,request,rp)==r,"exact original saved source/request unchanged")
    exclusive(out/"sculpt-snapshot-receipt.json",canonical({"schema":"fate.static-inspection.evaluated-relative-key-snapshot.v1","source_sha256":r["source_sha256"],"request_sha256":rp,"relative_key":r["relative_key"],"neutral_roles":neutral[0],"posed_roles":rows,"mask_sha256":sha(canonical(mask)),"witness_sha256":sha(wb),"serializer":receipt,"actual_raw_proof":independent,"actual_geometry_protection":proof,"source_unchanged":True,"unsigned":True,"native_verified":False,"stageable":False,"art_accepted":False}))
if __name__=="__main__":main()
