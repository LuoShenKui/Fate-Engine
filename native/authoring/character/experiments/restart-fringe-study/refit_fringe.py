"""Reference-driven fringe volume study, existing editable mesh only; preserves face/expression/UV.
Usage: blender -b BASE.blend --python-exit-code 2 -t 2 --python refit_fringe.py -- OUTPUT_DIR
Not an accepted runtime character, no private ref pixels. Same camera/light as baseline.
"""
import bpy, math, sys, json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=True)
sc=bpy.context.scene
S=.00065; X=256; Y=210; Z=1.435
def smooth(a,b,x):
 t=max(0,min(1,(x-a)/(b-a)));return t*t*(3-2*t)
def art(p):return p.x/S+X,p.y/S+Y,497-(p.z-Z)/S
def W(x,y,r):return Vector(((x-X)*S,(y-Y)*S,Z+(497-r)*S))
head=bpy.data.objects['Fate Art A01 | independent face control cage']
dep=bpy.context.evaluated_depsgraph_get(); et=BVHTree.FromObject(head,dep)
def scalp(x,r):
 # Full frontal projection. Beyond temples cap shape depth should gradually
 # recede to side of the head. Avoid unstable nearest-triangle at the silhouette.
 h,*_=et.ray_cast(W(x,-400,r),Vector((0,1,0)))
 if h is not None:return art(h)[1],True
 # Nearest valid ray at the same height, no nose/face projection texture.
 for k in range(1,128,4):
  xx=x+ k*(1 if x<X else -1)
  h,*_=et.ray_cast(W(xx,-400,r),Vector((0,1,0)))
  if h is not None:return art(h)[1]+min(34,k*.47),False
 return 110,False
def same_views(prefix):
 cam=bpy.data.objects['A01 front'];sc.camera=cam
 # Exact neutral framing and angles; all material/lighting unchanged.
 target=Vector((0,0,1.52));cam.data.ortho_scale=.5
 sc.render.resolution_x=sc.render.resolution_y=640
 sc.cycles.samples=8
 for n,yaw,pitch in [('front',0,0),('quarter',45,0),('profile',90,0),('opposite',270,0),('rear',180,0),('pitch',35,25)]:
  a=math.radians(yaw);p=math.radians(pitch)
  cam.location=target+Vector((2*math.sin(a)*math.cos(p),-2*math.cos(a)*math.cos(p),2*math.sin(p)))
  cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
  sc.render.filepath=str(out/(prefix+'-'+n+'.png'));bpy.ops.render.render(write_still=True)
same_views('baseline')
names=['A13 front flow | 01 | dominant side-part sweep','A13 front flow | 02 | interior swept wedge','A13 front flow | 03 | narrow central swept fringe','A17 | far bang curved underside']
receipt={}
for ix,n in enumerate(names):
 o=bpy.data.objects[n];d=o.data;orig=[v.co.copy() for v in d.vertices]
 for v,p in zip(d.vertices,orig):
  x,y,r=art(p)
  # Restore forehead-hugging mass rather than a projected brim. Smooth
  # envelope anchored at crown; preserve front x/z silhouette and signed UV.
  # Reduce gross projection, preserving some volume from reference bang.
  if r<88:continue
  yskin,inside=scalp(x,r)
  clearance=14+4*math.exp(-((r-195)/80)**2)
  # Keep active lash zone in front of skin but retain distinct hair layers.
  if ix==3:clearance-=4
  # Profile envelope outside projected skull: lock curves gently back into
  # temple; no longer extends to/beyond nose tip by multiple centimeters.
  limit=yskin-clearance
  weight=smooth(88,155,r)
  move=max(0,limit-y)*(.92 if ix==3 else .87)*weight
  if inside:move=min(move,max(0,yskin-y-4.5))
  v.co.y+=move*S
 d.update()
 delta=[(v.co-p).length for v,p in zip(d.vertices,orig)]
 receipt[n]={'vertices':len(delta),'changed':sum(q>1e-7 for q in delta),'max_mm':max(delta)*1000}
 # Repaired surface has identical vertex count, connectivity, UVs.
# All original shape keys untouched. Actual render, no inferred acceptance.
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fringe-volume-study.blend'),compress=True)
same_views('candidate')
# Check actual visible meshes and face collisions against evaluated scalp.
dep=bpy.context.evaluated_depsgraph_get();moved={}
for n in names:
 o=bpy.data.objects[n];ev=o.evaluated_get(dep);m=ev.to_mesh();m.calc_loop_triangles()
 deg=0;depth=0
 for t in m.loop_triangles:
  a,b,c=(m.vertices[i].co for i in t.vertices)
  if (b-a).cross(c-a).length*.5<1e-12:deg+=1
 for v in m.vertices:
  x,y,r=art(v.co);h,*_=et.ray_cast(W(x,-400,r),Vector((0,1,0)))
  # Only projected scalp/forehead area: suspicious behind front-plane
  # counts are a diagnostic, not a full mesh-intersection test.
  if h is not None and 88<=r<=335 and v.co.y>h.y:depth+=1
 receipt[n].update({'evaluated_triangles':len(m.loop_triangles),'degenerate':deg,'projected_behind_front_count_diagnostic':depth});ev.to_mesh_clear()
(out/'receipt.json').write_text(json.dumps({'same_cameras_and_lighting':True,'face_shapes_untouched':True,'runtime_acceptance':False,'art_acceptance':False,'fringe':receipt},indent=2))
