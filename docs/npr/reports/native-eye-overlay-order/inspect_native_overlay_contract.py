"""Actual authorized Shino FACE primitive metadata only, read-only.
No texture/pixel/coordinate exports. Native order emulates current bind-space
AABB-center sort; not actual GPU visibility, posed or stereo proof.
"""
import math, pathlib, struct, json, hashlib, sys
p=pathlib.Path(sys.argv[1]);raw=p.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5'
assert raw[:4]==b'glTF'
n=struct.unpack_from('<I',raw,12)[0];j=json.loads(raw[20:20+n]);binary=raw[28+n:];vrm=j['extensions']['VRM']
assert vrm['meta']['title']=='Sendagaya Shino' and vrm['meta']['licenseName']=='CC0'
def a(i):
 acc=j['accessors'][i];v=j['bufferViews'][acc['bufferView']]
 fmt='<'+{'SCALAR':1,'VEC3':3}[acc['type']]*{5123:'H',5125:'I',5126:'f'}[acc['componentType']]
 stride=v.get('byteStride',struct.calcsize(fmt));offset=v.get('byteOffset',0)+acc.get('byteOffset',0)
 return [struct.unpack_from(fmt,binary,offset+k*stride)for k in range(acc['count'])]
assert j['meshes'][0]['name']=='Face.baked'
rows=[]
for i,p in enumerate(j['meshes'][0]['primitives']):
 m=j['materials'][p['material']];pts=a(p['attributes']['POSITION']);idx=[r[0]for r in a(p['indices'])]
 center=[(min(pts[k][d]for k in idx)+max(pts[k][d]for k in idx))*.5 for d in range(3)]
 rows.append(dict(primitive=i,material=m['name'],alpha=m['alphaMode'],double_sided=m.get('doubleSided',False),triangles=len(idx)//3,author_vrm_render_queue=vrm['materialProperties'][p['material']]['renderQueue'],center=center))
blend=[r for r in rows if r['alpha']=='BLEND']
views=[]
for deg in range(0,360,45):
 # The existing source faces negative Z; yaw zero is front observer -Z.
 t=math.radians(deg);f=(math.sin(t),0,math.cos(t))
 ranked=sorted(blend,key=lambda r:-sum(x*y for x,y in zip(r['center'],f)))
 violations=[(r['primitive'],s['primitive'])for i,r in enumerate(ranked)for s in ranked[i+1:] if r['author_vrm_render_queue']>s['author_vrm_render_queue']]
 views.append(dict(front_relative_yaw_degrees=deg,approx_native_blend_draw_order=[r['primitive']for r in ranked],prior_queue_inversions=violations))
for r in rows:r.pop('center')
# Independent simple source-over arithmetic, illustrating why order is
# observable for overlapping semi-transparent pixels, not asserting overlap in Shino.
def over(dst,src):return [src[i]*src[3]+dst[i]*(1-src[3])for i in range(3)]
base=[.2,.2,.2];black=[0.,0.,0.,.5];white=[1.,1.,1.,.5]
report=dict(source_sha256=hashlib.sha256(raw).hexdigest(),license='CC0',metadata_only=True,source_exporter=vrm['exporterVersion'],face_primitives=rows,views=views,view_order_is_bind_centroid_cpu_not_gpu=True,original_MToon_queue_not_Fate_material_profile=True,visible_overlap_not_verified=True,illustrative_rgb_source_over={'black_then_white':over(over(base,black),white),'white_then_black':over(over(base,white),black)})
print(json.dumps(report,indent=2))
