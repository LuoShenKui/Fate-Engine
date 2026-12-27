"""Original independently authored Fate garment patterns.
No body triangles are copied; ring topology and open garment seams are authored here.
Independent fitted geometry and transferred girth fields; no cloth solver claim.
"""
import bpy,bmesh,math,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from math import sin,cos,pi,atan2
src,out=sys.argv[sys.argv.index('--')+1:];out=Path(out);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src);body=bpy.data.objects['Fate_BaseBody_v01'];rig=bpy.data.objects['Fate_HeadRig_v01']
def material(name,rgba):
 m=bpy.data.materials.new(name);m.diffuse_color=rgba;m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=rgba;return m
def mix(a,b,t):return {a:1-t,b:t}
def torso_w(z):
 if z<=1.005:return {'Fate_Pelvis':1}
 if z<1.12:return mix('Fate_Pelvis','Fate_Spine',(z-1.005)/.115)
 if z<1.25:return mix('Fate_Spine','Fate_Chest',(z-1.12)/.13)
 return {'Fate_Chest':1}
def pattern(name,rgba,rows,N,skirt=False):
 # z, halfwidth, front/back depth, pleat amplitude, skirt flares independent
 v=[];faces=[];wg=[];groups={}
 for i,(z,rx,ry,pleat) in enumerate(rows):
  for j in range(N):
   a=2*pi*j/N;fold=1+pleat*cos(10*a)
   zz=z if skirt else z-.050*max(0,(z-1.15)/.075)*abs(sin(a))**6
   v.append((rx*fold*sin(a),.003-ry*fold*cos(a),zz))
   if skirt:
    t=.95*max(0,min(1,(.93-z)/.22));l=max(0,min(1,.5+1.5*sin(a)));l=l*l*(3-2*l)
    wg.append({'Fate_Pelvis':1-t,'Fate_Thigh.L':t*l,'Fate_Thigh.R':t*(1-l)})
   else:wg.append(torso_w(zz))
   if i==0 or i==len(rows)-1:groups.setdefault('Hem' if i==0 else 'Waist' if skirt else 'Neckline',[]).append(len(v)-1)
 for i in range(len(rows)-1):
  for j in range(N):
   k=(j+1)%N;faces.append((i*N+j,i*N+k,(i+1)*N+k,(i+1)*N+j))
 m=bpy.data.meshes.new(name);m.from_pydata(v,[],faces);m.update();o=bpy.data.objects.new(name,m);bpy.context.collection.objects.link(o);o.parent=rig
 # Face winding outward for ascending z and clockwise front->right; validate.
 for p in m.polygons:p.use_smooth=not skirt
 m.materials.append(material(name,rgba));vg={}
 for i,weights in enumerate(wg):
  for bone,w in weights.items():
   if w<=0:continue
   if bone not in vg:vg[bone]=o.vertex_groups.new(name=bone)
   vg[bone].add([i],w,'REPLACE')
 for name,ids in groups.items():o.vertex_groups.new(name='SEM_'+name).add(ids,1,'REPLACE')
 mod=o.modifiers.new('Fate garment skin','ARMATURE');mod.object=rig;o['FateAssetOrigin']='Original independent garment pattern';o['FateGarmentFitScope']='Girth field; no physical cloth'
 o.shape_key_add(name='Basis')
 for key in body.data.shape_keys.key_blocks:
  if not key.name.startswith('FATE_BODY_DRAFT_'):continue
  k=o.shape_key_add(name=key.name)
  for i,(x,y,z) in enumerate(v):
   # Match original user control fields, retaining garment's own silhouette.
   if key.name.endswith('Waist'):
    a=max(0,1-((z-1.055)/.15)**2)**2;k.data[i].co.x=x*(1+.12*a)
   elif key.name.endswith('Shoulder'):
    a=max(0,1-((z-1.31)/.12)**2)**2;k.data[i].co.x=x*(1+.08*a)
   else:
    # Skirt is not attached to either leg. Adjust envelope for the widest
    # thigh silhouette, instead of pushing vertices toward crotch.
    a=max(0,1-((z-.70)/.19)**2)**2;k.data[i].co.x=x*(1+.09*a) if skirt else x
 return o
# Independently authored loose pleated A-line skirt. Waist sits over pelvic
# envelope; lower hem allows opposed thigh motion without attaching to legs.
skirt=pattern('Fate_Original_Pleated_Skirt',(.12,.18,.30,1),
 [(.64,.275,.195,.055),(.69,.261,.179,.055),(.76,.233,.149,.050),(.83,.207,.118,.036),(.89,.190,.102,.016),(.94,.184,.102,.005),(.99,.154,.088,0),(1.015,.146,.088,0)],80,True)
# Independent tailored torso shell, sleeveless crop vest first candidate.
top=pattern('Fate_Original_Tailored_Vest',(.88,.83,.73,1),
 [(1.02,.149,.091,0),(1.045,.136,.082,0),(1.075,.136,.083,0),(1.115,.139,.086,0),(1.155,.155,.095,0),(1.19,.166,.106,0),(1.225,.172,.109,0)],48)
def evaluated(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles()
 v=[a.co.copy() for a in m.vertices];t=[tuple(a.vertices) for a in m.loop_triangles];ev.to_mesh_clear();return v,t
def check(label):
 bpy.context.view_layer.update();bv,bt=evaluated(body);b=BVHTree.FromPolygons(bv,bt,all_triangles=True,epsilon=0)
 r={'label':label};trees=[]
 def quality(o,v,t,tree):
  ratios=[area(v,q)/ref for q,ref in zip(t,rest_areas[o.name]) if ref>1e-12]
  pairs={(i,j) for i,j in tree.overlap(tree) if i<j and not set(t[i])&set(t[j])}
  return {'self_overlap_pairs':len(pairs),'self_overlap_samples':[tuple(sum((v[k] for k in t[i]),Vector())/3) for i,j in sorted(pairs)[:8]],'degenerate_triangles':sum(area(v,q)<1e-10 for q in t),'min_area_ratio':min(ratios),'max_area_ratio':max(ratios)}
 r['body_quality']=quality(body,bv,bt,b)
 for o in (top,skirt):
  gv,gt=evaluated(o);g=BVHTree.FromPolygons(gv,gt,all_triangles=True,epsilon=0);trees.append(g)
  pairs=b.overlap(g);centers=[tuple(sum((gv[i] for i in gt[j]),Vector())/3) for _,j in pairs]
  # Test signed surface clearance via nearest surface normal; sampled at vertices.
  clear=[]
  for p in gv:
   q,n,idx,d=b.find_nearest(p)
   clear.append((p-q).dot(n))
  r[o.name]={'overlap_sample':centers[:4],'vertices':len(gv),'triangles':len(gt),'body_overlap_candidate_pairs':len(pairs),'minimum_signed_nearest_vertex_clearance_m':min(clear),'inside_vertices':sum(x<=0 for x in clear),**quality(o,gv,gt,g)}
 r['layer_overlap_pairs']=len(trees[0].overlap(trees[1]))
 return r
from itertools import product
def area(v,t):
 a,b,c=(v[i] for i in t);return (b-a).cross(c-a).length*.5
bpy.context.view_layer.update()
rest_areas={}
for o in (body,top,skirt):
 v,t=evaluated(o);rest_areas[o.name]=[area(v,q) for q in t]
proof=[]
poses={'neutral':{},'modest':{'Fate_UpperArm.L':15,'Fate_UpperArm.R':-15,'Fate_Thigh.L':15,'Fate_Thigh.R':-15,'Fate_ForeArm.L':40,'Fate_ForeArm.R':-40,'Fate_Shin.L':35,'Fate_Shin.R':35},'stride':{'Fate_Thigh.L':30,'Fate_Thigh.R':-25,'Fate_Shin.L':35,'Fate_Shin.R':15}}
poses['reverse_stride']={'Fate_Thigh.L':-25,'Fate_Thigh.R':30,'Fate_Shin.L':15,'Fate_Shin.R':35}
poses['arm_twist']={'Fate_UpperArm.L':20,'Fate_UpperArm.R':-20,'Fate_ForeArm.L':40,'Fate_ForeArm.R':-40}
parameters=['FATE_BODY_DRAFT_Waist','FATE_BODY_DRAFT_Shoulder','FATE_BODY_DRAFT_LegBuild']
samples=list(product((0,1),repeat=3))+[(.5,.5,.5),(.25,.75,.5),(.75,.25,.5)]
for values in samples:
 label=','.join(str(x) for x in values);weights=dict(zip(parameters,values))
 for o in (body,top,skirt):
  for k in o.data.shape_keys.key_blocks:
   if k.name.startswith('FATE_BODY_DRAFT_'):k.value=weights.get(k.name,0)
 for pn,pose in poses.items():
  for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=(math.radians(pose.get(b.name,0)),0,0)
  proof.append(check(label+'-'+pn))
for b in rig.pose.bones:b.rotation_euler=(0,0,0)
for o in (body,top,skirt):
 for k in o.data.shape_keys.key_blocks:
  if k.name.startswith('FATE_BODY_DRAFT_'):k.value=0
# Only the base advertises the editor's three grouped controls. The
# dependent garment targets keep their hidden names so they cannot be
# independently edited or detached from the same identity.
for k in body.data.shape_keys.key_blocks:
 if k.name.startswith('FATE_BODY_DRAFT_'):k.name='FATE_ID_Body'+k.name.removeprefix('FATE_BODY_DRAFT_')
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
(out/'fit-audit.json').write_text(json.dumps({'scope':'independent authored open garment patterns / sampled skinned fit, no cloth physics','cases':proof,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()},indent=2))
for r in proof:print(r)
