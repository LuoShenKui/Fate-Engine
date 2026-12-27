"""Two independently authored Fate hair silhouettes on the original B05 head.
Original scalp cross-sections from Fate generate_fate_head.py. No imported models.
Every lock is an authored 3D sweep with stable local UV coordinates.
"""
import bpy,bmesh,math,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from itertools import product
from math import sin,cos,pi,exp,sqrt
args=sys.argv[sys.argv.index('--')+1:];src,out,style=args[:3];graphic=len(args)==4 and args[3]=='graphic';assert len(args)==3 or graphic;out=Path(out);out.mkdir(parents=True,exist_ok=True);assert style in ('pixie','ponytail','bob') and (not graphic or style=='bob')
bpy.ops.wm.open_mainfile(filepath=src)
rig=bpy.data.objects['Fate_HeadRig_v01'];head=bpy.data.objects['Fate_Head_Base_v01']
hair=bpy.data.materials['Fate_Hair_Base'];capmat=bpy.data.materials['Fate_Hair_Cap_Painted']
for o in list(bpy.data.objects):
 if o.name.startswith(('Fate_Hair_Cap_Original','Fate_Fringe_','Fate_SideLock_','Fate_BackLock_','Fate_Module_')):bpy.data.objects.remove(o,do_unlink=True)
H=.225;Z0=1.435
PROFILE=[(0,.013,.039,.018),(.025,.022,.045,.026),(.075,.038,.053,.041),(.15,.054,.060,.052),(.25,.070,.067,.062),(.34,.079,.070,.072),(.44,.085,.070,.077),(.55,.089,.071,.080),(.65,.091,.071,.081),(.75,.087,.068,.077),(.84,.076,.060,.068),(.92,.058,.047,.051),(.97,.037,.030,.032),(1,0,0,0)]
def interp(t,c):
 for a,b in zip(PROFILE,PROFILE[1:]):
  if a[0]<=t<=b[0]:return a[c]+(b[c]-a[c])*(t-a[0])/(b[0]-a[0])
 return PROFILE[-1][c]
def surface(t,theta,offset=0):
 t=max(0,min(1,t));w=interp(t,1);x=w*sin(theta);c=cos(theta)
 if c>=0:
  y=-interp(t,2)*c**.57
  y+=.006*exp(-((abs(x)-.041)/.028)**2-((t-.515)/.087)**2)-.011*exp(-(x/.014)**2-((t-.366)/.060)**2)-.0035*exp(-(x/.014)**2-((t-.455)/.10)**2)-.0045*exp(-((abs(x)-.056)/.021)**2-((t-.37)/.12)**2)-.0035*exp(-(x/.024)**2-((t-.224)/.04)**2)
 else:y=-interp(t,3)*c
 # radial shell plus upward clearance near crown to avoid skull intersections
 return Vector((x+offset*sin(theta),y-offset*cos(theta),Z0+H*t+offset*.32*smooth(.6,1,t)))
def smooth(a,b,x):
 q=max(0,min(1,(x-a)/(b-a)));return q*q*(3-2*q)
def front(x,t,off):
 theta=math.asin(max(-.995,min(.995,x/max(interp(t,1),1e-5))))
 p=surface(t,theta,off);p.x=x;p.y-=.015*smooth(.038,.084,abs(x));return p
new=[]
def mesh(name,v,faces,mat,uv):
 data=bpy.data.meshes.new(name);data.from_pydata(v,[],faces);data.update()
 o=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(o);data.materials.append(mat);o.parent=rig
 for p in data.polygons:p.use_smooth=True
 lay=data.uv_layers.new(name='Fate_Hair_UV0')
 for p in data.polygons:
  for li in p.loop_indices:lay.data[li].uv=uv[data.loops[li].vertex_index]
 g=o.vertex_groups.new(name='Fate_Head');g.add(list(range(len(v))),1,'REPLACE');mod=o.modifiers.new('Fate original hair mount','ARMATURE');mod.object=rig
 o['FateHairModule']=style;o['FateOrigin']='Original authored sweep from Fate scalp profile';new.append(o);return o
def cap():
 n=80;nr=16;v=[];f=[];uv=[]
 for j in range(nr):
  q=j/nr
  for k in range(n):
   a=2*pi*k/n;c=cos(a)
   edge=.58+.16*max(0,c)-.19*max(0,-c) if style=='pixie' else .59+.16*max(0,c)-.24*max(0,-c)
   edge+=.026*sin(a)*max(0,c)
   t=edge+(1-edge)*q
   off=(.010 if style=='pixie' else .008)*(1-.22*q)+.002*sin(a*3)*sin(pi*q)
   p=surface(t,a,off);v.append(tuple(p));uv.append((k/n,q))
 for j in range(nr-1):
  for k in range(n):a=j*n+k;b=j*n+(k+1)%n;f.append((a,b,b+n,a+n))
 tip=len(v);v.append((0,0,Z0+H+.013));uv.append((.5,1))
 for k in range(n):a=(nr-1)*n+k;b=(nr-1)*n+(k+1)%n;f.append((a,b,tip))
 return mesh('Fate_Module_'+style+'_Cap',v,f,capmat,uv)
def lock(name,controls,widths,depths,preferred=(1,0,0),n=26):
 pv=[Vector(p) for p in controls];sections=12;v=[];f=[];uv=[]
 def sample(t):
  q=min(1,max(0,t))*(len(pv)-1);i=min(len(pv)-2,int(q));q-=i
  a,b,c,d=pv[max(0,i-1)],pv[i],pv[i+1],pv[min(len(pv)-1,i+2)]
  return .5*((2*b)+(-a+c)*q+(2*a-5*b+4*c-d)*q*q+(-a+3*b-3*c+d)*q*q*q)
 def interp(vals,t):
  x=t*(len(vals)-1);i=min(len(vals)-2,int(x));q=x-i;return vals[i]*(1-q)+vals[i+1]*q
 previous=None
 for i in range(n):
  t=i/(n-1);p=sample(t);axis=(sample(min(1,t+.015))-sample(max(0,t-.015))).normalized()
  side=Vector(preferred) if previous is None else previous.copy()
  side-=axis*side.dot(axis)
  if side.length<.05:
   side=Vector((0,1,0));side-=axis*side.dot(axis)
  side.normalize();previous=side
  depth=axis.cross(side).normalized();w=interp(widths,t);d=interp(depths,t)
  for j in range(sections):
   a=2*pi*j/sections;v.append(tuple(p+side*cos(a)*w*.5+depth*sin(a)*d*.5));uv.append((j/sections,t))
 for i in range(n-1):
  for j in range(sections):a=i*sections+j;b=i*sections+(j+1)%sections;f.append((a,b,b+sections,a+sections))
 f.append(tuple(reversed(range(sections))));f.append(tuple((n-1)*sections+j for j in range(sections)))
 return mesh('Fate_Module_'+style+'_'+name,v,f,hair,uv)
cap()
# Different front silhouettes, curved asymmetric part.
if style=='bob':
 # Mid-length side-parted original bob: rear ends stay beyond the neck
 # and shoulders, and the separate front locks use shorter cheek lengths.
 fr=[(-.055,-.087,.58),(-.033,-.066,.65),(-.013,-.038,.70),(.006,-.004,.71),(.025,.033,.65),(.044,.065,.62),(.055,.075,.64)]
 if graphic:
  # New art silhouette: swept broad graphic clumps, not round tube bangs.
  # Retain exposed eye apertures and intentionally asymmetric points.
  fr=[(-.054,-.083,.57),(-.043,-.067,.61),(-.029,-.041,.65),(-.015,-.009,.68),(.000,.028,.60),(.024,.064,.57),(.046,.079,.59)]
 for i,(sx,ex,t) in enumerate(fr):
  lock(f'Fringe_{i}',[front(sx,.90,.019),front((sx+ex)*.5,.78,.021),front(ex,t,.018)],
       [.032,.040,.0015] if graphic else [.026,.031,.002],
       [.009,.008,.0015] if graphic else [.013,.015,.002])
 for sign in (-1,1):
  for j in range(2):
   th=sign*(1.42+j*.27);lock(f'CheekLock_{sign}_{j}',[surface(.91,th,.025),surface(.65,th,.029),(sign*(.112+j*.006),.007+j*.022,1.48),(sign*(.086+j*.010),.025+j*.023,1.418+j*.014)],[.035,.041,.034,.002] if graphic else [.027,.034,.030,.002],[.010,.010,.008,.002] if graphic else [.014,.019,.014,.002],preferred=(1,0,0))
 for i in range(11):
  th=pi*.64+pi*.72*i/10;
  lock(f'BackBob_{i}',[surface(.89,th,.016),surface(.60,th,.020),surface(.33,th,.021),( .078*sin(th),-.100*cos(th)+.012,1.415+.018*abs(i-5)/5)],[.038,.042,.034,.002] if graphic else [.032,.035,.031,.002],[.010,.012,.011,.002] if graphic else [.014,.021,.020,.002],preferred=(cos(th),sin(th),0))
elif style=='pixie':
 fr=[(-.055,-.088,.57),(-.035,-.068,.65),(-.018,-.039,.68),(.001,-.004,.70),(.019,.034,.65),(.043,.070,.62),(.055,.075,.64)]
 for i,(sx,ex,t) in enumerate(fr):
  lock(f'Fringe_{i}',[front(sx,.90,.018),front((sx+ex)*.5,.78,.020),front(ex,t,.016)],[.026,.027,.002],[.013,.016,.002])
 # Short cheek/ear taper with short crown silhouette and asymmetric part.
 for s in (-1,1):
  for i in range(3):
   th=s*(1.2+i*.28);p=[surface(.91,th,.013),surface(.66,th,.017),surface(.43+.025*i,th,.013)]
   lock(f'Temple_{s}_{i}',p,[.025,.030,.002],[.014,.018,.002],preferred=(0,1,0))
 for i in range(1,12):
  th=pi*.52+pi*.96*i/12
  lock(f'Layer_{i}',[surface(.90,th,.016),surface(.69,th,.019),surface(.46,th,.018),surface(.34+.19*(abs(i-6)/6)**4,th,.018)],[.030,.034,.030,.002],[.015,.020,.016,.002],preferred=(cos(th),sin(th),0))
else:
 # Sweeping bangs lift the left eye and frame the right cheek.
 fr=[(-.043,-.087,.57),(-.021,-.068,.64),(.004,-.044,.70),(.020,-.012,.74),(.035,.028,.72),(.054,.067,.65),(.054,.076,.66)]
 for i,(sx,ex,t) in enumerate(fr):
  lock(f'Fringe_{i}',[front(sx,.91,.019),front((sx+ex)*.5,.80,.020),front(ex,t,.018)],[.027,.032,.002],[.011,.016,.002])
 for s in (-1,1):
  th=s*1.43
  lock(f'FaceFrame_{s}',[surface(.91,th,.025),surface(.66,th,.029),(s*.118,-.012,1.465),(s*.099,.003,1.413)],[.027,.032,.025,.002],[.013,.014,.012,.002],preferred=(1,0,0))
 # Pull independent scalp strands toward the tie. Tie itself and ponytail
 # all mount to the original Head bone: physical secondary motion pending.
 tie=Vector((0,.102,1.627))
 # A broad root sleeve physically bridges rear scalp and tie; the first
 # tied silhouette showed a visible gap in side view despite collision pass.
 lock('RootGather',[(0,.079,1.626),(0,.089,1.627),tie+Vector((0,.005,0))],[.041,.056,.043],[.032,.039,.034],preferred=(1,0,0),n=16)
 # The painted scalp cap is pulled to the tie; candidate sweep locks
 # were rejected on local self-intersection and are not retained.
 # Long tail curved outward behind shoulders, with irregular tips and real silhouette.
 for i in range(9):
  a=2*pi*i/9
  radial=Vector((cos(a),0,sin(a)))
  root=tie+radial*.018
  p1=Vector((.008+.032*cos(a),.154+.015*sin(a),1.602+.024*sin(a)))
  p2=Vector((.020+.053*cos(a),.178+.019*sin(a),1.449+.014*sin(a)))
  p3=Vector((.027+.047*cos(a),.159+.015*sin(a),1.313+.023*cos(2*a)))
  tip=Vector((.036+.038*cos(a),.155+.016*sin(a),1.251+.025*sin(2*a)))
  lock(f'Tail_{i}',[root,p1,p2,p3,tip],[.021,.041,.043,.032,.0018],[.015,.026,.026,.021,.002],preferred=(1,0,0),n=36)
 # Original tie band (small torus) wrapped around root with opaque blue color.
 mat=bpy.data.materials.new('Fate_Original_Ponytail_Tie');mat.diffuse_color=(.13,.23,.43,1);mat.use_nodes=True;mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=mat.diffuse_color
 v=[];f=[];uv=[];N=36;M=10
 for i in range(N):
  a=i*2*pi/N
  for j in range(M):
   b=j*2*pi/M;r=.028+.005*cos(b)
   v.append((tie.x+r*cos(a),tie.y+.005*sin(b),tie.z+r*sin(a)));uv.append((i/N,j/M))
 for i in range(N):
  for j in range(M):
   a=i*M+j;b=i*M+(j+1)%M;c=((i+1)%N)*M+(j+1)%M;d=((i+1)%N)*M+j;f.append((a,b,c,d))
 mesh('Fate_Module_ponytail_Tie',v,f,mat,uv)
if graphic:
 # Three broad hand-painted values, restrained asymmetric highlight, no
 # repetitive fine grain across each clump. Original material/asset workflow.
 def paint(mat,name,fn):
  im=bpy.data.images.new(name,256,256,alpha=True);pixels=[]
  for j in range(256):
   for i in range(256):pixels.extend((*fn(i/255,j/255),1.))
  im.pixels.foreach_set(pixels);im.pack()
  nodes=mat.node_tree.nodes;shader=nodes.get('Principled BSDF')
  for l in list(shader.inputs['Base Color'].links):mat.node_tree.links.remove(l)
  tx=nodes.new('ShaderNodeTexImage');tx.name=name;tx.image=im;mat.node_tree.links.new(tx.outputs['Color'],shader.inputs['Base Color'])
  shader.inputs['Base Color'].default_value=(1,1,1,1)
 def mix(a,b,t):return tuple(x*(1-t)+y*t for x,y in zip(a,b))
 def lockpaint(u,v):
  facing=smooth(-.1,.75,cos(2*pi*(u-.25)));body=mix((.075,.037,.027),(.14,.071,.052),facing)
  arc=.53+.075*cos(2*pi*(u-.22))
  shape=(1-smooth(.016,.043,abs(v-arc)))*facing*smooth(.11,.22,v)*(1-smooth(.75,.98,v))
  return mix(body,(.30,.18,.13),shape*.69)
 def cappaint(u,v):
  lane=.5+.5*cos(2*pi*3*u+.35*sin(v*4))
  return mix((.075,.037,.027),(.135,.069,.049),.3+.25*lane)
 paint(hair,'Fate_Original_Graphic_Hair_Clump_v2',lockpaint)
 paint(capmat,'Fate_Original_Graphic_Hair_Cap_v2',cappaint)
 # Stagger the painted highlights per authored clump: never a uniform
 # reflective headband across bangs. Preserve U orientation and zero/one tips.
 for k,o in enumerate(sorted((o for o in new if o.data.materials[0]==hair),key=lambda x:x.name)):
  phase=.12*sin(k*2.18)+.05*cos(k*.82)
  for uv in o.data.uv_layers.active.data:
   u,v=uv.uv
   uv.uv.y=max(0,min(1,v+phase*sin(pi*v)))

def tree(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles()
 v=[x.co.copy() for x in m.vertices];t=[tuple(x.vertices) for x in m.loop_triangles];ev.to_mesh_clear()
 return BVHTree.FromPolygons(v,t,all_triangles=True),v,t
# Head and collision proxy surfaces from original asset. Overlapping layered
# hair locks are intentional, but no hair/body, eye, or skin intersections.
targets=[o for o in bpy.data.objects if o.type=='MESH' and o not in new and (
 o.name.startswith(('Fate_Head_Base','Fate_Neck_Interface','Fate_Eye_Surface','Fate_UpperLid','Fate_LowerLid','Fate_Ear_','Fate_BaseBody','Fate_Original_Tailored_Vest','Fate_Original_Collar')))]
cases=[]
grouped='FATE_ID_OriginalEyeOpen' in head.data.shape_keys.key_blocks
eye_objects=[o for o in targets if o.data.shape_keys and 'FATE_EYE_DRAFT_Round' in o.data.shape_keys.key_blocks]
body_objects=[o for o in bpy.data.objects if o.type=='MESH' and o.data.shape_keys and any(k.name.endswith('Waist') for k in o.data.shape_keys.key_blocks)]
for values in list(product((0,1),repeat=3)):
 for k,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),values):head.data.shape_keys.key_blocks[k].value=w
 for eyes in ((0,0),(.5,0),(1,0),(0,.5),(0,1)) if grouped else ((0,0),):
  if grouped:
   head.data.shape_keys.key_blocks['FATE_ID_OriginalEyeOpen'].value=eyes[0]
   head.data.shape_keys.key_blocks['FATE_ID_OriginalEyeSharp'].value=eyes[1]
   for o in eye_objects:
    o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Round'].value=eyes[0]
    o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Sharp'].value=eyes[1]
  for body_weight in (0,1) if grouped else (0,):
   for o in body_objects:
    for k in o.data.shape_keys.key_blocks:
     if k.name.endswith(('Waist','Shoulder','LegBuild')):k.value=body_weight
   bpy.context.view_layer.update()
   targets_t=[(o.name,tree(o)[0]) for o in targets];collisions={}
   for o in new:
    g,v,t=tree(o)
    for name,b in targets_t:
     n=len(g.overlap(b))
     if n:collisions[o.name+' / '+name]=n
   cases.append({'shape':values,'eyes':eyes,'body_max':body_weight,'hair_to_body_pairs':collisions})
for o in eye_objects+body_objects:
 for k in o.data.shape_keys.key_blocks:k.value=0
for k in head.data.shape_keys.key_blocks:k.value=0
bpy.context.view_layer.update();selfbad={};degen=0
for o in new:
 g,v,t=tree(o)
 for q in t:
  a,b,c=[v[k] for k in q];degen+=((b-a).cross(c-a).length<1e-10)
 pairs={(a,b) for a,b in g.overlap(g) if a<b and not set(t[a])&set(t[b])}
 if pairs:selfbad[o.name]=len(pairs)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
proof={'style':style,'graphic_candidate':graphic,'objects':len(new),'hair_vertices':sum(len(o.data.vertices) for o in new),'cases':cases,'self_overlap':selfbad,'degenerate_triangles':degen,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()}
(out/'hair-fit-audit.json').write_text(json.dumps(proof,indent=2));print(proof)
