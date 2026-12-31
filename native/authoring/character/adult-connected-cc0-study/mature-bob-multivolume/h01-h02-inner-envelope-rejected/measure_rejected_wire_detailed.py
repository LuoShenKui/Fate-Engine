"""Read existing rejected wire vertices and scalp only; no preview/mesh/render creation or save."""
import bpy, sys, hashlib, json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,receipt=map(Path,sys.argv[sys.argv.index('--')+1:])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads(receipt.read_text())
assert sha(source)==r['blend_sha256']=='18a6d91954bca0c88ee5af83fb272bd4370f7d9da5673bbbeb7724699ad3f537'
assert not r['strict_two_volume_source_pass'] and all(not x['individual_strict_source_pass'] for x in r['locks'].values())
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
scene=bpy.context.scene
scalp=scene.objects['ExactPrimary02ScalpWitness']
assert len(scalp.data.polygons)==r['source_scalp_triangle_count'] and len(scalp.data.vertices)==r['source_scalp_vertex_count']
assert all(len(p.vertices)==3 for p in scalp.data.polygons)
V=[scalp.matrix_world@v.co for v in scalp.data.vertices];T=[tuple(p.vertices)for p in scalp.data.polygons]
tree=BVHTree.FromPolygons(V,T,all_triangles=True)
def signed(point):
    q,n,i,d=tree.find_nearest(point)
    assert q is not None and d is not None
    return 1000*(point-q).dot(n)
def cross(a,b):
    diff=b-a;dist=diff.length
    if dist<1e-9:return False
    p,_,_,hit=tree.ray_cast(a,diff/dist,dist)
    return p is not None and 1e-6<hit<dist-1e-6
answer={}
for name,lr in r['locks'].items():
    guide=scene.objects[name+'_EditableRootToTaper'];assert guide.type=='MESH' and len(guide.data.polygons)==0
    assert scene.objects.get(name+'_PrimaryVolume_Draft') is None
    pv=[guide.matrix_world@v.co for v in guide.data.vertices]
    expected=lr['artist_section_rows'];n=16;assert len(pv)==16*len(expected)
    out=[];rings=[];intervals=[]
    for i,row in enumerate(expected):
        ring=pv[n*i:n*(i+1)];center=sum(ring,Vector((0,0,0)))/n
        assert (center-Vector(row[0])).length<1e-6
        ds=[signed(v)for v in ring];rings.append(ring)
        if (name=='H01' and i in (4,5,6,7,8)) or (name=='H02' and i in (4,5,6)):
            rootx=(ring[0]-center).normalized();rooty=(ring[4]-center).normalized()
            print('RING',name,i,[(j,round(ds[j],3))for j in range(n)])
            print('NORMALS',name,i,[(j,round(tree.find_nearest(ring[j])[1].dot(rootx),3),round(tree.find_nearest(ring[j])[1].dot(rooty),3))for j in range(n)])
        out.append(dict(row=i,center_local_signed_nearest_mm=round(signed(center),6),ring_min_local_signed_nearest_mm=round(min(ds),6),ring_max_local_signed_nearest_mm=round(max(ds),6),
          ring_vertices_negative_below_point_one_mm=sum(x<-.1 for x in ds),
          ring_edge_crossings=sum(cross(ring[j],ring[(j+1)%n])for j in range(n))))
    for i,(a,b) in enumerate(zip(rings,rings[1:])):
        # Read existing corresponding vertices; query only straight segment paths
        # used by canonical side triangulation. No surface triangles are generated here.
        longitudinal=sum(cross(a[j],b[j])for j in range(n))
        diagonal=sum(cross(a[j],b[(j+1)%n])for j in range(n))
        if i>0 and (longitudinal or diagonal):print('CROSS',name,i,'long',[j for j in range(n)if cross(a[j],b[j])],'diag',[j for j in range(n)if cross(a[j],b[(j+1)%n])])
        intervals.append(dict(interval=i,canonical_root_interval=i==0,longitudinal_edge_crossings=longitudinal,canonical_diagonal_segment_crossings=diagonal))
    answer[name]={"ring_rows":out,"side_intervals":intervals}
assert sha(source)==r['blend_sha256']
print('AGGREGATE_JSON_BEGIN')
print(json.dumps({"kind":"fate.rejected.h01h02.readonly_wire_clearance.v1","source_wire_sha256":sha(source),"rejected_receipt_sha256":sha(receipt),"scalp_triangle_count":len(T),"scalp_vertex_count":len(V),"scope":"nearest oriented surface local sign (not exact solid signed distance), actual ring edge and would-be side-segment ray crossings, endpoints excluded 1um; diagnostics only; no new volume, surface generation, canonical acceptance, or render","locks":answer,"source_unchanged":True,"art_or_runtime_accepted":False},sort_keys=True))
print('AGGREGATE_JSON_END')
