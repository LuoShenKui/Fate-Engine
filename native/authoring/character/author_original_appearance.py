"""Original anime material painting for the exact Fate B04 authored asset.
No imported character imagery. UV-driven graphic hair/eye and opaque outfit palettes.
"""
import bpy, math,sys,json,hashlib
from pathlib import Path
from math import sin,cos,pi,exp,sqrt,atan2
src,out=sys.argv[sys.argv.index('--')+1:];out=Path(out);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src)
def tex(name,mat,fn,n=256):
 image=bpy.data.images.new(name,n,n,alpha=True)
 pixels=[]
 for j in range(n):
  for i in range(n):
   rgb=fn(i/(n-1),j/(n-1));pixels.extend((*[min(1,max(0,c)) for c in rgb],1))
 image.pixels.foreach_set(pixels);image.pack()
 nodes=mat.node_tree.nodes;shader=nodes.get('Principled BSDF')
 for l in list(shader.inputs['Base Color'].links):mat.node_tree.links.remove(l)
 t=nodes.new('ShaderNodeTexImage');t.name=name;t.image=image;mat.node_tree.links.new(t.outputs['Color'],shader.inputs['Base Color'])
 shader.inputs['Base Color'].default_value=(1,1,1,1);mat.diffuse_color=(1,1,1,1)
 return image
def col(mat,rgb):
 m=bpy.data.materials[mat];m.diffuse_color=(*rgb,1);m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*rgb,1)
def mix(a,b,t):return tuple(x*(1-t)+y*t for x,y in zip(a,b))
def smooth(a,b,x):q=max(0,min(1,(x-a)/(b-a)));return q*q*(3-2*q)
skin=(.94,.72,.59)
col('Fate_Head_Skin',skin);col('Fate_Neck_Skin',skin)
# Original graphic hair: broad main value, distinct tapered lock highlight
# and narrow softly-edged fine strands, not a flat bright band.
hair=bpy.data.materials['Fate_Hair_Base'];cap=hair.copy();cap.name='Fate_Hair_Cap_Painted';bpy.data.objects['Fate_Hair_Cap_Original'].data.materials[0]=cap
def lock(u,v):
 # Cross section wrap, phase variation along each lock and tapered highlight.
 base=(.19,.095,.046)
 grain=.016*cos(2*pi*(u*3+.12*sin(v*5)))+.012*sin(2*pi*(u*5+v*.22))
 root=smooth(.0,.22,v);tip=1-smooth(.72,1.,v)
 hi=exp(-((v-(.40+.09*sin(2*pi*u)))/.115)**2)*(.35+.65*max(0,cos(2*pi*(u-.25))))*root*tip
 edge=exp(-((v-(.40+.09*sin(2*pi*u)))/.045)**2)*.26
 return tuple(c+grain*(.65 if k else 1)+hi*d*.62+edge*d*.45 for k,(c,d) in enumerate(zip(base,(.24,.135,.072))))
def captex(u,v):
 base=(.16,.072,.033);grain=.016*cos(2*pi*(u*13+.20*sin(v*4)))+.010*cos(2*pi*u*21)
 # curved patch near crown, broken by scalp's own angular strand lanes.
 hi=exp(-((v-(.48+.1*sin(2*pi*(u-.1))))/.14)**2)*(.18+.82*max(0,cos(2*pi*(u*3+.1))))*(.35+.65*max(0,cos(2*pi*(u-.12))))
 return tuple(c+grain+hi*d for c,d in zip(base,(.15,.086,.039)))
tex('Fate_Original_Hair_Lock_Paint',hair,lock);tex('Fate_Original_Hair_Cap_Paint',cap,captex)
# Offset each original lock UV along the authored direction to avoid the
# same painted highlight lining up into a straight headband.
for k,o in enumerate(sorted((x for x in bpy.data.objects if x.name.startswith(('Fate_Fringe_','Fate_SideLock_','Fate_BackLock_'))),key=lambda x:x.name)):
 for uv in o.data.uv_layers.active.data:
  uv.uv.y=max(0,min(1,uv.uv.y+.035*sin(k*1.73)*sin(pi*uv.uv.y)))
# Stronger violet-blue limbal ring and tapered iris highlights, still one
# continuous original eye surface, no floating reconstruction.
def eye(u,v):
 x=(u-.5)*2;z=(v-.5)*2
 base=(.94-.22*max(0,z),.95-.17*max(0,z),.99-.09*max(0,z))
 rr=sqrt((x/.52)**2+(z/.89)**2)
 if rr<1:
  a=atan2(z/.89,x/.52);fib=(.5+.5*sin(35*a+5*sin(7*a)))*.085;light=smooth(.1,.95,-z)
  core=(.055+light*.12+fib,.20+light*.35+fib,.36+light*.38+fib)
  rim=smooth(0,.13,1-rr);base=mix((.018,.025,.066),core,rim)
  if (x/.19)**2+(z/.53)**2<1:base=(.011,.016,.038)
  if ((x+.15)/.12)**2+((z-.33)/.15)**2<1 or ((x-.18)/.045)**2+((z+.31)/.06)**2<1:base=(.99,.99,1)
  if .68<rr<.9 and z<-.4:base=mix(base,(.46,.73,.95),.25)
 return base
tex('Fate_Original_Iris_Jewel',bpy.data.materials['Fate_Eye_Surface'],eye)
# Original opaque base garments via explicit semantic per-polygon UV atlas
# zones. One base mesh and one signed material role retained.
body=bpy.data.objects['Fate_BaseBody_v01'];mesh=body.data
lay=mesh.uv_layers.active or mesh.uv_layers.new(name='Fate_Original_Body_Paint_UV')
for p in mesh.polygons:
 x,y,z=p.center
 if abs(x)>.38 and z<.87:region=2;v=smooth(.68,.88,z)
 elif abs(x)>.17 and z> .87:region=1;v=smooth(.85,1.35,z)
 elif z<.88:region=3;v=smooth(0,.90,z)
 else:region=0;v=smooth(.88,1.43,z)
 for li in p.loop_indices:
  lay.data[li].uv=((region+.5)/4,v)
def basepaint(u,v):
 k=min(3,int(u*4))
 if k==0:
  return mix((.72,.75,.83),(.87,.89,.93),smooth(.1,.8,v))
 if k==1:
  return mix((.075,.10,.18),(.83,.85,.9),smooth(.04,.12,v))
 if k==2:return (.96,.84,.76)
 return mix((.04,.055,.093),(.095,.13,.22),smooth(.07,.17,v))
tex('Fate_Original_Opaque_Body_Paint',bpy.data.materials['Fate_BaseBody_Neutral'],basepaint)
# Patterned navy tailored vest and pleated skirt. Vest coordinates currently
# none: explicit pattern UVs on independent authored garment rings.
for objname in ['Fate_Original_Tailored_Vest','Fate_Original_Pleated_Skirt']:
 o=bpy.data.objects[objname];m=o.data;lay=m.uv_layers.active or m.uv_layers.new(name='Fate_Pattern_Paint_UV')
 lo=min(v.co.z for v in m.vertices);hi=max(v.co.z for v in m.vertices)
 for p in m.polygons:
  for li in p.loop_indices:
   v=m.vertices[m.loops[li].vertex_index].co
   a=(atan2(v.x,-v.y)+2*pi)%(2*pi)
   lay.data[li].uv=(a/(2*pi),(v.z-lo)/(hi-lo))
def vest(u,v):
 base=(.83,.85,.9)
 edge=max(1-smooth(.0,.025,v),smooth(.94,.99,v))
 # quiet slate shirt seam / short front placket, no corset color break
 stripe=exp(-((min(u,1-u))/.010)**2)
 return mix(mix(base,(.36,.42,.56),stripe*.42),(.64,.69,.79),edge*.4)
def skirt(u,v):
 base=(.085,.135,.26)
 plaid=(.23,.31,.43)
 stripe=max(exp(-((sin(2*pi*u*20))/.20)**2),exp(-((sin(2*pi*v*4))/.16)**2))
 base=mix(base,plaid,.21*stripe)
 return mix(base,(.45,.32,.13),.65*exp(-((v-.055)/.012)**2))
tex('Fate_Original_Vest_Pattern',bpy.data.materials['Fate_Original_Tailored_Vest'],vest)
tex('Fate_Original_Skirt_Pattern',bpy.data.materials['Fate_Original_Pleated_Skirt'],skirt)

# Original school-inspired collar and bow, independent authored fabric
# components, rigid to the upper torso/neck rather than baked into the face.
def small_fabric(name,coords,faces,rgb,bone='Fate_Chest'):
 m=bpy.data.materials.new(name);m.diffuse_color=(*rgb,1);m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*rgb,1)
 data=bpy.data.meshes.new(name);data.from_pydata(coords,[],faces);data.update()
 o=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(o);data.materials.append(m)
 r=bpy.data.objects['Fate_HeadRig_v01'];o.parent=r;g=o.vertex_groups.new(name=bone);g.add(list(range(len(coords))),1,'REPLACE')
 mod=o.modifiers.new('Original apparel skin','ARMATURE');mod.object=r
 return o
for sign in (-1,1):
 small_fabric('Fate_Original_Collar_'+str(sign),[(sign*.016,-.064,1.407),(sign*.050,-.071,1.381),(sign*.052,-.089,1.340),(sign*.009,-.086,1.365)],[(0,1,2),(0,2,3)],(.76,.79,.88))
 # Tapered asymmetric drawn ribbon with a raised central fold.
 small_fabric('Fate_Original_Bow_'+str(sign),[(sign*.006,-.104,1.352),(sign*.040,-.103,1.371),(sign*.049,-.103,1.341),(sign*.014,-.110,1.345),(sign*.028,-.111,1.357)],[(0,1,4),(1,2,4),(2,3,4),(3,0,4)],(.10,.20,.40))
 small_fabric('Fate_Original_Bow_Tail_'+str(sign),[(sign*.005,-.102,1.346),(sign*.014,-.102,1.347),(sign*.027,-.108,1.305),(sign*.013,-.108,1.309)],[(0,1,2),(0,2,3)],(.10,.20,.40))
small_fabric('Fate_Original_Bow_Knot',[(-.009,-.112,1.361),(.009,-.112,1.361),(.010,-.115,1.344),(-.010,-.115,1.344)],[(0,1,2),(0,2,3)],(.15,.29,.52))

bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
print('Original appearance GLB SHA',hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest())
