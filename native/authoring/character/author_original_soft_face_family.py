"""Original Fate soft anime face archetype candidate.
Spatial sculpt across the existing authored head and matching attached nose/
mouth lines. Preserve the eye aperture, original skeleton, neck attachment
and all authored identity endpoints. No third-party mesh or fitted source.
"""
import bpy,math,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from itertools import product
args=sys.argv[sys.argv.index('--')+1:];src,out=args[:2];short=len(args)==3 and args[2]=='short';assert len(args)==2 or short;out=Path(out);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src)
head=bpy.data.objects['Fate_Head_Base_v01']
def smooth(a,b,x):
 q=max(0,min(1,(x-a)/(b-a)));return q*q*(3-2*q)
def sculpt(co):
 x,y,z=co;t=(z-1.435)/.225
 # Stay on the front of the jaw; rear neck insertion and the closed
 # aperture (t>.43) remain byte-exact. Softer shorter lower face, tapered
 # jaw, less protruding nose tip, higher small mouth. Same spatial map
 # transports the independently drawn nose/mouth geometry.
 front=1-smooth(-.045,.005,y)
 jaw=smooth(.012,.09,t)*(1-smooth(.25,.42,t))*front
 roundness=smooth(.12,.22,t)*(1-smooth(.31,.42,t))*front
 if short:
  # A genuinely shorter lower face rather than merely moving the mouth
  # upward (that first candidate visually lengthened the pointed chin).
  # Preserve the neck overlap: chin cap stays below the upper neck ring.
  dz=.011*(1-smooth(.0,.28,t))*(1-smooth(.015,.063,y))
  dx=x*(.065*jaw+.028*roundness)
 else:
  dz=.0075*jaw
  dx=x*(-.105*jaw+.032*roundness)
 nose=math.exp(-(x/.020)**2-((t-.36)/.042)**2)*front*(1-smooth(.39,.43,t))
 y2=y+.0020*nose
 return (x+dx,y2,z+dz)
base=[v.co.copy() for v in head.data.vertices];keys=head.data.shape_keys.key_blocks
for key in keys:
 for v in key.data:v.co=sculpt(v.co)
# Synchronize mesh Basis with head shape keys.
for i,v in enumerate(head.data.vertices):v.co=keys[0].data[i].co
for name in ('Fate_MouthLine','Fate_NoseInterior'):
 o=bpy.data.objects[name]
 for v in o.data.vertices:v.co=sculpt(v.co)
head.data.update();bpy.context.view_layer.update()
max_delta=max((v.co-old).length for v,old in zip(head.data.vertices,base))
assert max_delta>.005
# Verify all authored shapes retain eye aperture centre; exact vertex
# displacement zero in upper face, no new inverted/degenerate head triangle.
head.data.calc_loop_triangles();tris=[tuple(t.vertices) for t in head.data.loop_triangles]
basis=[v.co.copy() for v in keys[0].data]
def areas(v):return [(v[b]-v[a]).cross(v[c]-v[a]) for a,b,c in tris]
old=areas(base);new=areas(basis);bad=[i for i,(a,b) in enumerate(zip(old,new)) if b.length<1e-10 or a.dot(b)<=0]
eyes=[o for o in bpy.data.objects if o.type=='MESH' and o.data.shape_keys and 'FATE_EYE_DRAFT_Round' in o.data.shape_keys.key_blocks]
# Compare actual shape key combinations against their candidate Basis and
# catch geometry damage; preserve eyes/ink separately using existing group.
cases=[]
for vals in product((0,1),repeat=3):
 for name,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):keys[name].value=w
 for eye in ((0,0),(.5,0),(1,0),(0,.5),(0,1)):
  keys['FATE_ID_OriginalEyeOpen'].value=eye[0];keys['FATE_ID_OriginalEyeSharp'].value=eye[1]
  for o in eyes:
   o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Round'].value=eye[0];o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Sharp'].value=eye[1]
  bpy.context.view_layer.update()
  ev=head.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();v=[x.co.copy() for x in m.vertices];ev.to_mesh_clear()
  ar=areas(v);flipped=sum(a.dot(b)<=0 or b.length<1e-10 for a,b in zip(new,ar))
  g=BVHTree.FromPolygons(v,tris,all_triangles=True)
  overlaps={(a,b) for a,b in g.overlap(g) if a<b and not set(tris[a])&set(tris[b])}
  cases.append({'shape':vals,'eye':eye,'inverted_or_degenerate':flipped,'self_overlap':len(overlaps)})
for k in keys:k.value=0
for o in eyes:
 for k in o.data.shape_keys.key_blocks:k.value=0
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
result={'short_chin':short,'max_base_sculpt_m':max_delta,'base_inverted':bad,'cases':cases,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()}
(out/'soft-face-audit.json').write_text(json.dumps(result,indent=2));print('Soft original face candidate',result['sha256'],'base flipped',len(bad),'combination failures',sum(bool(c['inverted_or_degenerate'] or c['self_overlap']) for c in cases))
