"""Original coherent eye-aperture family: one local deformation field for
the head eye loops, curved corneal surfaces and graphic eyelid ribbons.
This is an authored candidate, not yet an editor control.
"""
import bpy,math,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from math import exp,sqrt,sin,cos,asin
from itertools import product
src,out=sys.argv[sys.argv.index('--')+1:];out=Path(out);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src);head=bpy.data.objects['Fate_Head_Base_v01']
H=.225;Z0=1.435
P=[(0,.013,.039,.018),(.025,.022,.045,.026),(.075,.038,.053,.041),(.15,.054,.060,.052),(.25,.070,.067,.062),(.34,.079,.070,.072),(.44,.085,.070,.077),(.55,.089,.071,.080),(.65,.091,.071,.081),(.75,.087,.068,.077),(.84,.076,.060,.068),(.92,.058,.047,.051),(.97,.037,.030,.032),(1,0,0,0)]
def interp(t,c):
 for a,b in zip(P,P[1:]):
  if a[0]<=t<=b[0]:return a[c]+(b[c]-a[c])*(t-a[0])/(b[0]-a[0])
 return P[-1][c]
def fy(x,z):
 t=(z-Z0)/H;w=interp(t,1);c=cos(asin(max(-.995,min(.995,x/max(w,1e-5)))))
 return -interp(t,2)*c**.57+.006*exp(-((abs(x)-.041)/.028)**2-((t-.515)/.087)**2)-.011*exp(-(x/.014)**2-((t-.366)/.060)**2)-.0035*exp(-(x/.014)**2-((t-.455)/.10)**2)-.0045*exp(-((abs(x)-.056)/.021)**2-((t-.37)/.12)**2)-.0035*exp(-(x/.024)**2-((t-.224)/.04)**2)
def smooth(a,b,x):
 q=max(0,min(1,(x-a)/(b-a)));return q*q*(3-2*q)
def change(p,style,force=False,sign=None):
 wx,hy,tilt=(1.0,1.30,0.0) if style=='soft' else (1.07,.70,.0036)
 x,y,z=p;sign=sign or (1 if x>0 else -1);xc=sign*.044;zc=Z0+H*.515
 if y>-.005 and not force:return Vector(p)
 dx=x-xc;dz=z-zc
 # Preserve aperture and smoothly taper the deformation across its
 # surrounding original anatomical patch. Centerline and ear excluded.
 radius=sqrt((dx/.030)**2+(dz/.017)**2)
 w=1. if force else 1-smooth(1.18,2.45,radius)
 if not force:
  w*=smooth(.002,.015,abs(x))*(1-smooth(.074,.084,abs(x)))

 if w<=0:return Vector(p)
 if style=='soft':hy=1.30 if dz>=0 else 1.0
 nx=x+dx*(wx-1)*w;nz=z+(dz*(hy-1)+sign*dx/.030*tilt)*w
 ny=y+(fy(nx,nz)-fy(x,z))
 return Vector((nx,ny,nz))
def triangle_data(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[r.co.copy() for r in m.vertices];t=[tuple(k.vertices) for k in m.loop_triangles];ev.to_mesh_clear();return v,t
def audit():
 bpy.context.view_layer.update();v,t=triangle_data(head);tree=BVHTree.FromPolygons(v,t,all_triangles=True)
 p={(a,b) for a,b in tree.overlap(tree) if a<b and not set(t[a])&set(t[b])}
 deg=sum((v[q[1]]-v[q[0]]).cross(v[q[2]]-v[q[0]]).length<1e-10 for q in t)
 lens={}
 for s in ('L','R'):
  o=bpy.data.objects['Fate_Eye_Surface_'+s];ev,et=triangle_data(o);e=BVHTree.FromPolygons(ev,et,all_triangles=True)
  # ignore intended aperture-boundary contacts if triangle has a common
  # border vertex; report actual non-boundary overlap.
  def shared(a,b):return any((v[i]-ev[j]).length<2e-6 for i in t[a] for j in et[b])
  pairs=[(a,b) for a,b in tree.overlap(e) if not shared(a,b)]
  lens[s]=len(pairs)
 return {'head_self_pairs':len(p),'head_degenerate':deg,'nonboundary_eye_pairs':lens}
baseline=audit()
# Preserve original identity deltas, add two *draft* grouped eye endpoints
# in head, two corneas and four lid ribbons. No runtime exposure until grouped
# native validation and UV reprojection prove these streams in tandem.
aperture=set()
for vert in head.data.vertices:
 if any(head.vertex_groups[g.group].name.startswith('EyeAperture.') for g in vert.groups):aperture.add(vert.index)
objects=[head]+[bpy.data.objects[stem+s] for s in ('L','R') for stem in ('Fate_Eye_Surface_','Fate_UpperLid_','Fate_LowerLid_')]
for o in objects:
 if not o.data.shape_keys:o.shape_key_add(name='Basis')
 base=o.data.shape_keys.key_blocks[0]
 for name,style in [('FATE_EYE_DRAFT_Round','soft'),('FATE_EYE_DRAFT_Sharp','sharp')]:
  k=o.shape_key_add(name=name)
  for i,v in enumerate(base.data):
   k.data[i].co=change(v.co,style,i in aperture if o==head else True,None if o==head else (1 if o.name.endswith('_L') else -1))
def clear():
 for o in objects:
  for k in o.data.shape_keys.key_blocks:k.value=0
def seteyes(r,s):
 for o in objects:
  o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Round'].value=r;o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Sharp'].value=s
clear();bpy.context.view_layer.update();basev,baset=triangle_data(head)
def normal(v,q):
 a,b,c=[v[i] for i in q];return (b-a).cross(c-a)
base_norm=[normal(basev,q) for q in baset]
def exact_seam():
 hv,ht=triangle_data(head);results={}
 for side,suf in [('EyeAperture.L','L'),('EyeAperture.R','R')]:
  ring=[v.index for v in head.data.vertices if any(head.vertex_groups[g.group].name==side for g in v.groups)]
  ev,et=triangle_data(bpy.data.objects['Fate_Eye_Surface_'+suf])
  results[suf]=max(min((hv[i]-p).length for p in ev) for i in ring)
 return results
cases=[]
for vals in product((0,1),repeat=3):
 clear()
 for key,weight in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):head.data.shape_keys.key_blocks[key].value=weight
 for r,s in ((0,0),(.5,0),(1,0),(0,.5),(0,1)):
  seteyes(r,s);bpy.context.view_layer.update();v,t=triangle_data(head);assert t==baset
  pairs=[(i,normal(v,q).dot(n)/n.length_squared) for i,(n,q) in enumerate(zip(base_norm,t)) if n.length_squared>1e-18];ratios=[r for _,r in pairs];worst=min(pairs,key=lambda p:p[1])[0];worst_tri=tuple(tuple(basev[k]) for k in t[worst])
  cases.append({'face':vals,'eye':[r,s],**audit(),'aperture_seam_max_m':exact_seam(),'min_oriented_area_ratio':min(ratios),'worst_triangle':worst_tri,'worst_triangle_index':worst})
clear()
# Advertise only the two coordinated controls on the head; dependent
# corneas and lids remain hidden and cannot be edited independently.
head.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Round'].name='FATE_ID_OriginalEyeOpen'
head.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Sharp'].name='FATE_ID_OriginalEyeSharp'
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
proof={'scope':'grouped original draft eye shapes; no runtime control yet','baseline':baseline,'cases':cases,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()};(out/'eye-controls-audit.json').write_text(json.dumps(proof,indent=2));print('cases',len(cases),'min area',min(c['min_oriented_area_ratio'] for c in cases),'max seam',max(max(c['aperture_seam_max_m'].values()) for c in cases),'overlaps',sum(c['head_self_pairs']+sum(c['nonboundary_eye_pairs'].values()) for c in cases))
