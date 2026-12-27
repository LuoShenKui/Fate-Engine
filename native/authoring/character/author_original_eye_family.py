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
src,out,style=sys.argv[sys.argv.index('--')+1:];out=Path(out);out.mkdir(parents=True,exist_ok=True);assert style in ('soft','sharp')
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
wx,hy,tilt=(.94,1.20,-.0015) if style=='soft' else (1.08,.64,.0042)
def change(p,force=False,sign=None):
 x,y,z=p;sign=sign or (1 if x>0 else -1);xc=sign*.044;zc=Z0+H*.515
 if y>-.005 and not force:return Vector(p)
 dx=x-xc;dz=z-zc
 # Preserve aperture and smoothly taper the deformation across its
 # surrounding original anatomical patch. Centerline and ear excluded.
 radius=sqrt((dx/.030)**2+(dz/.017)**2)
 w=1. if force else 1-smooth(1.04,1.75,radius)
 if not force:
  w*=smooth(.002,.015,abs(x))
  if style=='soft':w*=smooth(Z0+H*.435,Z0+H*.455,z)
 if w<=0:return Vector(p)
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
# Exact eye-loop membership must remain shared with corneal boundary. The
# rest of the head uses a compact geometry field; existing keys remain.
aperture=set()
for v in head.data.vertices:
 if any(head.vertex_groups[g.group].name.startswith('EyeAperture.') for g in v.groups):aperture.add(v.index)
for k in head.data.shape_keys.key_blocks:
 for i,co in enumerate(k.data):co.co=change(co.co,i in aperture)
for v in head.data.vertices:v.co=head.data.shape_keys.key_blocks[0].data[v.index].co
for s,sign in [('L',1),('R',-1)]:
 for stem in ('Fate_Eye_Surface_','Fate_UpperLid_','Fate_LowerLid_'):
  o=bpy.data.objects[stem+s]
  for v in o.data.vertices:v.co=change(v.co,True,sign)
  if stem=='Fate_Eye_Surface_':
   # Maintain physical iris projection instead of stretching a painted pupil
   # with the aperture. Sharper eyes close around the unscaled iris.
   uv=o.data.uv_layers.active
   for li,l in enumerate(o.data.loops):
    co=o.data.vertices[l.vertex_index].co
    uv.data[li].uv=(.5+(co.x-sign*.044)/.064,.5+(co.z-(Z0+H*.515))/.034)
# Existing candidate's original eyebrow shapes are separate authored ribbons;
# retain them to avoid confusing eyelid silhouette with eyebrow expression.
cases=[]
for vals in product((0,1),repeat=3):
 for key,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):head.data.shape_keys.key_blocks[key].value=w
 cases.append({'shapes':vals,**audit()})
for k in head.data.shape_keys.key_blocks:k.value=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
proof={'style':style,'baseline':baseline,'cases':cases,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()};(out/'eye-family-audit.json').write_text(json.dumps(proof,indent=2));print(proof)
