"""One deliberate macro artist placement of actual independent pattern.
Original body snapshot only collision reference. No fitting/skin offset,
no C topology, no pointwise nearest-body optimization, no seam gate drop.
"""
import bpy,sys,json,math,hashlib,importlib
from pathlib import Path
from collections import Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];module,source_recipe,out=args[:3];bake_if_valid=len(args)>3 and args[3]=='--bake-if-valid';out=Path(out);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=Path(bpy.data.filepath);h=sha(source);prior=json.loads(Path(source_recipe).read_text());m=importlib.import_module(module).garment
sc=next(s for s in bpy.data.scenes if s.get('fate_artist_pattern_sample_only') and s.fate_garment.collider);bpy.context.window.scene=sc;body=sc.fate_garment.collider
objs={o[m.TAG]:o for o in sc.objects if m.TAG in o};assert set(objs)==set(prior['pieces']) and len(objs)==9
old={n:{'flat':[list(v.co)for v in o.data.shape_keys.key_blocks[m.FLAT].data],'paths':o[m.SEAMS],'topo':m.topo(o.data)} for n,o in objs.items()}
before={}
for n,o in objs.items():
 flat,arr,t,pol,bd=m.raw_arrays(o);before[n]=arr;assert [list(p)for p in flat]==prior['pieces'][n]['flat_xyz_m']
# Manual high-level placement handles for artist. Rigid front/back panels
# pulled away from body, placket in front layer, collars lifted and
# separated. Sleeves are *open* U-arrangements around existing upperarm
# bone guide with wider radius, not starting closed in concave armpit.
# The flat seam metrics and draft topology remain exact.
handles={}
def handle(name,delta,desc):
 o=bpy.data.objects.new('ART Arrange '+name,None);o.empty_display_type='ARROWS';o.empty_display_size=.045;o.location=delta;o['ArtistPlacementIntent']=desc;sc.collection.objects.link(o);handles[name]={'handle_object':o.name,'translation_xyz_m':list(delta),'description':desc};return o
for name,o in objs.items():
 key=o.data.shape_keys.key_blocks[m.ARR];inv=o.matrix_world.inverted();sgn=1 if name.endswith('_L')else -1
 if name.startswith('Front_')and name!='Front_Placket':
  delta=Vector((sgn*.008,-.042,.006));H=handle(name,delta,'Pull front panel forward as one artist piece, separate center and side seams');P=[v+H.location for v in before[name]]
 elif name.startswith('Back_'):
  delta=Vector((sgn*.008,.040,.006));H=handle(name,delta,'Pull rear panel back as one artist piece, separate back center and side seams');P=[v+H.location for v in before[name]]
 elif name=='Front_Placket':
  H=handle(name,Vector((0,-.045,.006)),'Move placket with front layer, no vertex fit');P=[v+H.location for v in before[name]]
 elif name.startswith('Collar_'):
  H=handle(name,Vector((sgn*.028,-.012,.044)),'Lift independent collar leaf out from neck and opposite leaf');P=[v+H.location for v in before[name]]
 else:
  # Artist-set macro bend around the known original upper-arm rest axis.
  # Direct open-arc placement from the independent flat pattern, not a
  # surface fit/nearest point. The two longitudinal seam sides start
  # separated on underarm opening so opposing surfaces are not squeezed.
  head=Vector((sgn*.159,0,1.326));tail=Vector((sgn*.294,-.005,1.075));axis=(tail-head).normalized();outer=Vector((sgn*-axis.z,0,abs(axis.x))).normalized();front=Vector((0,-1,0))
  f=[v.co.copy()for v in o.data.shape_keys.key_blocks[m.FLAT].data];xmin=min(v.x for v in f);xmax=max(v.x for v in f);ymin=min(v.y for v in f);ymax=max(v.y for v in f)
  H=handle(name,Vector((sgn*.020,0,.006)),'Open sleeve placement to 260-degree loose arc around artist upper-arm axis without closing underarm seam')
  handles[name].update({'manual_open_arc_degrees':260.,'manual_radius_m':.066,'artist_original_upperarm_head_xyz_m':list(head),'artist_original_upperarm_tail_xyz_m':list(tail)})
  P=[]
  for v in f:
   x=(v.x-xmin)/(xmax-xmin);t=.055+.58*(ymax-v.y)/(ymax-ymin);theta=math.radians(50+260*x);center=head.lerp(tail,t)+H.location;direction=-outer*math.cos(theta)+front*math.sin(theta)
   P.append(center+direction*(.066+.003*math.cos(theta)))
 for i,p in enumerate(P):key.data[i].co=inv@p
 m.switch_key(o,m.ARR)
 assert [list(v.co)for v in o.data.shape_keys.key_blocks[m.FLAT].data]==old[name]['flat'] and o[m.SEAMS]==old[name]['paths']and m.topo(o.data)==old[name]['topo']
bpy.context.view_layer.update()
# Original body unchanged actual snapshot, source scene arrangement
# editable macro transforms and exact source pattern path mapping retained.
bp,bt=m.collider_data(body,bpy.context.evaluated_depsgraph_get());bodyhash=m.canonical({'p':[list(p)for p in bp],'t':[list(t)for t in bt]});assert bodyhash==prior['source_body_snapshot_sha256']
arr=[];faces=[];facepanel=[];offset={};pairs=[];actualarr={}
for n,o in objs.items():
 f,a,t,poly,bd=m.raw_arrays(o);offset[n]=len(arr);arr.extend(a);faces.extend(tuple(offset[n]+i for i in q)for q in t);facepanel.extend([n]*len(t));actualarr[n]=[list(p)for p in a]
for S in prior['actual_artist_tool_recorded_seams']:
 A,B=S['A'],S['B'];aa=[offset[A['panel']]+i for i in A['path']];bb=[offset[B['panel']]+i for i in B['path']];pairs.extend(zip(aa,bb))
union=list(range(len(arr)))
def root(i):
 while union[i]!=i:union[i]=union[union[i]];i=union[i]
 return i
for a,b in pairs:union[root(a)]=root(b)
tree=BVHTree.FromPolygons(bp,bt,all_triangles=True,epsilon=0);T,raw,declared,other=m.raw_self(arr,faces,[root(i)for i in range(len(arr))]);cross=T.overlap(tree);pc=Counter(facepanel[i]for i,j in cross)
gap=max((arr[a]-arr[b]).length for a,b in pairs)
actual_doc=None;error=None
try:actual_doc,cc,tt=m.collect(list(objs.values()),body,bpy.context.evaluated_depsgraph_get(),60)
except m.GuardError as e:error=str(e)
recipe={'kind':'one deliberate artist manual macro placement original 9-panel pattern','source_pattern_sha256':sha(source_recipe),'source_private_arranged_blend_sha256':h,'source_body_snapshot_sha256':bodyhash,'handles':handles,'arranged_world_xyz_m_by_panel':actualarr,'flat_pattern_and_ordered_seam_paths_unchanged':True,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False};(out/'manual-placement-source.json').write_text(json.dumps(recipe,indent=2)+'\n')
receipt={'scope':'actual installed0.4 independent one macro artist 3D placement, original body collision reference, no iterative skin fit','source_recipe_sha256':sha(out/'manual-placement-source.json'),'actual_marker_handles':len(handles),'actual_panel_count':len(objs),'flat_pattern_topology_and_ordered_seams_exact':True,'actual_initial_arranged_gap_max_m':gap,'actual_initial_body_pairs':len(cross),'actual_initial_body_contact_by_panel':dict(pc),'actual_initial_raw_self_pairs':raw,'actual_initial_declared_same_seam_pairs':declared,'actual_initial_nonseam_self_pairs':other,'actual_tool_preflight_pass':actual_doc is not None,'actual_tool_preflight_error':error,'actual_sequential_bake_performed':False,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
sc.name='UNAPPROVED Artist blouse macro placement';sc['fate_artist_manual_macro_placement']=True
bpy.data.libraries.write(str(out/'private-manual-artist-arrangement.blend'),{sc},compress=True,fake_user=True)
if actual_doc is not None and bake_if_valid:
 d=m.stage(actual_doc,cc,tt);bpy.context.window.scene=d;proof=m.simulate(d,bpy.context);(out/'actual-manual-placement-sewing-proof.json').write_text(json.dumps(proof,indent=2)+'\n');receipt['actual_sequential_bake_performed']=True;receipt['actual_source_contact_and_seam_gate_pass']=proof['source_contact_and_seam_gate_pass'];receipt['actual_sewing_proof_sha256']=sha(out/'actual-manual-placement-sewing-proof.json')
(out/'actual-manual-placement-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');assert sha(source)==h
print('DONE ACTUAL MANUAL ARRANGEMENT',json.dumps(receipt,indent=2))
