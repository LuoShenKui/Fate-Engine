"""Hair-only aggregate read-only benchmark. No pixels, geometry, indices, or coordinates emitted."""
import argparse, collections, hashlib, json, math, pathlib, struct
import numpy as np

PIN="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
parser=argparse.ArgumentParser()
parser.add_argument("source",type=pathlib.Path)
args=parser.parse_args()
b=args.source.read_bytes()
assert hashlib.sha256(b).hexdigest()==PIN and b[:4]==b'glTF'
n=struct.unpack_from('<I',b,12)[0];j=json.loads(b[20:20+n]);buf=b[28+n:]
assert j['extensions']['VRM']['meta']['title']=='Sendagaya Shino' and j['extensions']['VRM']['meta']['licenseName']=='CC0'
def acc(i):
    a=j['accessors'][i];v=j['bufferViews'][a['bufferView']]
    dtype=np.dtype({5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']])
    dim={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]
    stride=v.get('byteStride',dim*dtype.itemsize);off=v.get('byteOffset',0)+a.get('byteOffset',0)
    return np.ndarray((a['count'],dim),dtype=dtype,buffer=buf,offset=off,strides=(stride,dtype.itemsize))
assert len(j['meshes'][2]['primitives'])==48
assert all(j['nodes'][i]['translation']==[0,0,0] and j['nodes'][i]['rotation']==[0,0,0,1] and j['nodes'][i]['scale']==[1,1,1] for i in (1,151))
def mesh(p):
    return acc(p['attributes']['POSITION']).astype(float),acc(p['indices']).astype(int).reshape(-1,3)
prims=j['meshes'][2]['primitives'];parts=[mesh(p) for p in prims]
back=[p for p in j['meshes'][1]['primitives'] if j['materials'][p['material']]['name'].endswith('HairBack_00_HAIR')]
assert len(back)==1
parts.append(mesh(back[0]))
head=next(k for k,i in enumerate(j['skins'][2]['joints']) if j['nodes'][i]['name']=='J_Bip_C_Head')
def stat(a):
    return {k:round(float(v),6) for k,v in [('min',min(a)),('median',np.median(a)),('max',max(a))]}
rings=[];roots=[];excluded=0;outliers=0
for p,(V,T) in zip(prims,parts):
    a=p['attributes'];uv=acc(a['TEXCOORD_0']);J=acc(a['JOINTS_0']);W=acc(a['WEIGHTS_0']);used=np.unique(T)
    groups=collections.defaultdict(dict)
    for i in used:
        wp=float(W[i][J[i]==head].sum());v=tuple(V[i]);g=groups[round(float(uv[i,1]),5)]
        if v in g:assert abs(g[v]-wp)<1e-5
        g[v]=wp
    root=groups[min(groups)];tip=groups[max(groups)]
    roots.append(np.mean(list(root),axis=0))
    if not all(len(g)==4 for g in groups.values()):
        excluded+=1;continue
    uvrows=sorted(groups)
    # Use actual V rows, not inferred authored curves. Root is low V, corroborated by head weight.
    root_w=np.mean(list(root.values()));tip_w=np.mean(list(tip.values()))
    if root_w<tip_w:outliers+=1
    X=[np.array(list(groups[k])) for k in uvrows];centers=np.array([x.mean(axis=0) for x in X])
    # Thin/diamond cross-sections: span along principal axes of each row (nonparametric).
    spans=[]
    for x in X:
        _,_,vh=np.linalg.svd(x-x.mean(axis=0),full_matrices=False)
        span=np.sort(np.ptp((x-x.mean(axis=0))@vh[:2].T,axis=0))[::-1]*1000
        spans.append(span)
    s=np.array(spans)
    mid=s[np.argmax(s[:,0])]
    # Absolute root/tip spans and ratio against each lock's actual max width/depth.
    r,t=s[0],s[-1]
    lengths=np.linalg.norm(np.diff(centers,axis=0),axis=1)*1000
    chord=np.linalg.norm(centers[-1]-centers[0])*1000
    if min(mid)<1e-8 or np.max(s[:,0])<1e-8 or np.max(s[:,1])<1e-8:raise ValueError('nonvolumetric row')
    rings.append(dict(rows=len(s),root_weight=float(root_w),tip_weight=float(tip_w),length=float(lengths.sum()),bending=float(lengths.sum()/chord) if chord>1e-6 else 0.0,
                      maxwidth=float(s[:,0].max()),depth_at_maxwidth=float(mid[1]),width_depth=float(mid[0]/mid[1]),
                      root_width_ratio=float(r[0]/s[:,0].max()),tip_width_ratio=float(t[0]/s[:,0].max()),
                      root_depth_ratio=float(r[1]/s[:,1].max()),tip_depth_ratio=float(t[1]/s[:,1].max())))
# Root underlayer distance (point-to-triangle incl edges); geometry only, not owner/skin contact.
BV,BT=parts[-1];B=BV[BT]
def point_tri_dist(P,tri):
    A,B,C=tri;u=B-A;v=C-A;w=P-A
    n=np.cross(u,v);nn=np.dot(n,n)
    if nn>1e-22:
        H=P-n*np.dot(w,n)/nn
        q=H-A;uu=np.dot(u,u);uv=np.dot(u,v);vv=np.dot(v,v);det=uu*vv-uv*uv
        if det>1e-25:
            s=(vv*np.dot(q,u)-uv*np.dot(q,v))/det
            t=(uu*np.dot(q,v)-uv*np.dot(q,u))/det
            if s>=0 and t>=0 and s+t<=1:return float(np.linalg.norm(P-H))
    ds=[]
    for X,Y in ((A,B),(B,C),(C,A)):
        d=Y-X;dd=np.dot(d,d);f=np.clip(np.dot(P-X,d)/dd,0,1) if dd>0 else 0.
        ds.append(float(np.linalg.norm(P-(X+f*d))))
    return min(ds)
root_back=[1000*min(point_tri_dist(P,tri) for tri in B)for P in roots]
# Coarse geometry projected occupancy, depth and silhouette ownership. No alpha/material,
# no occlusion by head, no emitted coordinate grids. Per-lock coverage counts once.
def coverage(yaw,cell=.002):
    th=math.radians(yaw);h=np.array([math.cos(th),0,-math.sin(th)]);cam=np.array([math.sin(th),0,math.cos(th)])
    proj=[np.stack((V@h,V[:,1],V@cam),axis=1) for V,T in parts]
    allp=np.concatenate([P[np.unique(T)] for P,(_,T)in zip(proj,parts)])
    lo=np.floor(allp[:,:2].min(axis=0)/cell)*cell;hi=np.ceil(allp[:,:2].max(axis=0)/cell)*cell
    nx,ny=np.ceil((hi-lo)/cell).astype(int)+2
    assert nx*ny<2_000_000
    masks=[];depths=[]
    for P,(_,T) in zip(proj,parts):
        depth=np.full((ny,nx),-np.inf)
        pp=P.copy();pp[:,:2]=(pp[:,:2]-lo)/cell+.5
        for ids in T:
            a,b,c=pp[ids];x0,y0=np.maximum(0,np.floor(np.min([a[:2],b[:2],c[:2]],axis=0)).astype(int));x1,y1=np.minimum([nx-1,ny-1],np.ceil(np.max([a[:2],b[:2],c[:2]],axis=0)).astype(int))
            if x1<x0 or y1<y0:continue
            u=b-a;v=c-a;det=u[0]*v[1]-u[1]*v[0]
            if abs(det)<1e-12:continue
            yy,xx=np.mgrid[y0:y1+1,x0:x1+1];dx=xx-a[0];dy=yy-a[1]
            s=(dx*v[1]-dy*v[0])/det;t=(u[0]*dy-u[1]*dx)/det
            good=(s>=-1e-8)&(t>=-1e-8)&(s+t<=1+1e-8)
            val=np.where(good,a[2]+s*u[2]+t*v[2],-np.inf)
            sl=depth[y0:y1+1,x0:x1+1];np.maximum(sl,val,out=sl)
        masks.append(np.isfinite(depth));depths.append(depth)
    M=np.asarray(masks);D=np.asarray(depths);Lm=M[:-1];U=Lm.any(axis=0);L=Lm.sum(axis=0);A=M.any(axis=0)
    border=A&~(np.roll(A,1,0)&np.roll(A,-1,0)&np.roll(A,1,1)&np.roll(A,-1,1));assert not np.any(A[[0,-1],:]) and not np.any(A[:,[0,-1]])
    winner=np.argmax(D,axis=0);bc=np.bincount(winner[border],minlength=len(parts));ic=np.bincount(winner[A],minlength=len(parts))
    def frac(x,y):return round(float(x/y),6)
    return dict(yaw_deg=yaw,coarse_union_cells=int(A.sum()),hair_lock_union_cells=int(U.sum()),overlap_2plus_lock_fraction=frac((L>=2).sum(),U.sum()),
                overlap_4plus_lock_fraction=frac((L>=4).sum(),U.sum()),max_locks_covering_cell=int(L.max()),
                lock_union_cell_coverage_median=float(np.median(L[U])),
                underlayer_geometry_overlap_with_locks_fraction=frac((M[-1]&U).sum(),M[-1].sum()),
                underlayer_unique_total_union_fraction=frac((M[-1]&~U).sum(),A.sum()),
                frontmost_lock_count=int(np.count_nonzero(ic[:-1])),
                frontmost_lock_silhouette_count=int(np.count_nonzero(bc[:-1])),
                largest_single_lock_silhouette_fraction=frac(bc[:-1].max(),border.sum()),
                frontmost_underlayer_silhouette_fraction=frac(bc[-1],border.sum()))
result={"kind":"fate.hair.assembly.private_reference.aggregate.v1","source_sha256":PIN,"hair_primitive_count":48,"no_asset_coordinates_or_pixels":True,
        "four_vertex_uv_row_lock_count":len(rings),"excluded_nonuniform_uv_rows_count":excluded,"root_weight_direction_outlier_count":outliers,
        "cross_section_stats":{k:stat([r[k]for r in rings]) for k in rings[0]},
        "root_centroid_to_underlayer_triangle_distance_mm":stat(root_back),
        "root_centroid_within_5mm_of_underlayer_count":sum(x<=5 for x in root_back),
        "projection_grid_cell_mm":2,"projection_scope":"raw glTF hair geometry only, ignores skin/other occlusion and alpha texture; overlaps are projected, not physical contacts",
        "projection_aggregate":[coverage(x)for x in (0,45,90,180)],
        "art_or_runtime_accepted":False}
print(json.dumps(result,indent=2,sort_keys=True))
