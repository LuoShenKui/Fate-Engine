"""Independent actual Blender sewn source manifold, exact semantic seams,
pose coincidence and contact evidence. Not native v3 binding/physical approval.
"""
import bpy,sys,json,math,hashlib,collections,struct
from pathlib import Path
from itertools import product
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB
from verify_original_full_head_contact import verify as verify_original_blink,projected_area,depth_at
import numpy as np
args=sys.argv[sys.argv.index('--')+1:];extended=len(args)==4 and args[3]=='--extended';assert len(args)==3 or extended;source,study,out=map(Path,args[:3])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
def need(ok,msg):
    if not ok:raise ValueError(msg)
r=json.loads((study/'sewn-study-receipt.json').read_text());blend=study/'artist-sewn-continuous.blend';physical=study/'physical-contact-source.json';need(r['kind']=='unsigned_artist_sewn_original_v3_source_study'and not r['signed_runtime']and not r['native_bound']and r['source_glb_sha256']==sha(source)and r['editable_blender_sha256']==sha(blend)and r['physical_contact_reference_sha256']==sha(physical),'Exact separate sewn source review inputs required');need(not out.exists()and not out.is_symlink(),'Choose fresh review receipt')
g=GLB(source.read_bytes());ns={n['name']:n for n in g.doc['nodes']};palette=[g.doc['nodes'][i]['name']for i in g.doc['skins'][0]['joints']]
def ac(i):a=g.doc['accessors'][i];_,_,rows=g.accessor(i,a['type'],[a['componentType']],morph='sparse'in a);return list(rows)
def xyz(v):return Vector((v[0],-v[2],v[1]))
bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False);o=bpy.data.objects[r['continuous_node']];rig=bpy.data.objects['Fate_HeadRig_v01'];pieces={k:bpy.data.objects[v['node']]for k,v in r['semantic_pieces'].items()};need(o.type=='MESH'and rig.type=='ARMATURE'and all(p.type=='MESH'for p in pieces.values()),'Actual source DCC objects missing')
for p in pieces.values():p.hide_set(False)
mesh=o.data;mesh.calc_loop_triangles();tri=[tuple(t.vertices)for t in mesh.loop_triangles];need(len(mesh.vertices)==r['vertices']and len(tri)==r['triangles'],'Actual source mesh counts changed')
need([q.value for q in mesh.attributes['ART_SewnGlobalVertex'].data]==list(range(len(mesh.vertices))),'Actual continuous global vertex ownership changed')
# Independently validate actual Blender manifold and the exact two retained
# source eye aperture boundary loops. No head/neck/body rest gaps permitted.
e=collections.defaultdict(list)
for t in tri:
    for a,b in zip(t,t[1:]+t[:1]):e[tuple(sorted((a,b)))].append((a,b))
need(all(len(x)<=2 and (len(x)==1 or x[0]==tuple(reversed(x[1])))for x in e.values()),'Actual manifold orientation failure')
adj=collections.defaultdict(set);bound=collections.defaultdict(set)
for (a,b),rows in e.items():
    adj[a].add(b);adj[b].add(a)
    if len(rows)==1:bound[a].add(b);bound[b].add(a)
need(all(len(q)==2 for q in bound.values()),'Actual eye boundary not a simple loop');seen=set();bcounts=[]
for i in bound:
    if i in seen:continue
    stack=[i];n=0
    while stack:
        q=stack.pop()
        if q in seen:continue
        seen.add(q);n+=1;stack.extend(bound[q]-seen)
    bcounts.append(n)
need(sorted(bcounts)==[26,26],'Actual opening outside original eye rings');seen=set();stack=[0]
while stack:
    i=stack.pop()
    if i in seen:continue
    seen.add(i);stack.extend(adj[i]-seen)
need(len(seen)==len(mesh.vertices),'Actual source continuous mesh split')

def manifold_vertex_links(v,triangles,label):
    need(len({tuple(sorted(t))for t in triangles})==len(triangles),label+' duplicate geometric topology face')
    links=[collections.defaultdict(set)for _ in v]
    for a,b,c in triangles:
        need(len({a,b,c})==3 and (v[b]-v[a]).cross(v[c]-v[a]).length>1e-10,label+' actual degenerate face')
        for i,j,k in ((a,b,c),(b,c,a),(c,a,b)):links[i][j].add(k);links[i][k].add(j)
    for i,l in enumerate(links):
        need(l,label+' isolated vertex');degrees=[len(x)for x in l.values()];need(all(n in (1,2)for n in degrees) and degrees.count(1)in (0,2),label+' nonmanifold vertex link')
        seen=set();stack=[next(iter(l))]
        while stack:
            q=stack.pop()
            if q in seen:continue
            seen.add(q);stack.extend(l[q]-seen)
        need(len(seen)==len(l),label+' disconnected vertex link fan')

def actual_piece_topology(obj,expected):
    m=obj.data;m.calc_loop_triangles();ts=[tuple(t.vertices)for t in m.loop_triangles];manifold_vertex_links([v.co for v in m.vertices],ts,obj.name);edges=collections.defaultdict(list);adj=collections.defaultdict(set)
    for t in ts:
        for a,b in zip(t,t[1:]+t[:1]):edges[tuple(sorted((a,b)))].append((a,b));adj[a].add(b);adj[b].add(a)
    need(all(len(q)<=2 and (len(q)==1 or q[0]==tuple(reversed(q[1])))for q in edges.values()),obj.name+' semantic edge manifold/winding')
    seen=set();stack=[0]
    while stack:
        q=stack.pop()
        if q in seen:continue
        seen.add(q);stack.extend(adj[q]-seen)
    need(len(seen)==len(m.vertices),obj.name+' disconnected semantic mesh')
    bd=collections.defaultdict(set)
    for (a,b),x in edges.items():
        if len(x)==1:bd[a].add(b);bd[b].add(a)
    need(all(len(q)==2 for q in bd.values()),obj.name+' invalid semantic boundaries');seen=set();counts=[]
    for start in bd:
        if start in seen:continue
        stack=[start];n=0
        while stack:
            q=stack.pop()
            if q in seen:continue
            seen.add(q);n+=1;stack.extend(bd[q]-seen)
        counts.append(n)
    need(sorted(counts)==sorted(expected),obj.name+' unexpected semantic boundary inventory');return {'vertices':len(m.vertices),'triangles':len(ts),'boundary_loops':sorted(counts),'vertex_link_single_fan':True,'connected':True}
manifold_vertex_links([v.co for v in mesh.vertices],tri,'Actual continuous source')
semantic_topologies={role:actual_piece_topology(p,{'head':[26,26,64],'neck':[64,48],'body':[48]}[role])for role,p in pieces.items()}

# Actual original retained vertex/shape endpoint/skin geometry, source-only.
def vw(obj,i):return {obj.vertex_groups[q.group].name:q.weight for q in obj.data.vertices[i].groups if q.weight>0}
def sk(obj,k,i):
    d=obj.data.shape_keys
    if not d or k not in d.key_blocks:return Vector()
    return d.key_blocks[k].data[i].co-d.key_blocks[0].data[i].co
source_errors={};source_targets={};source_uv_error=0.;cursor=0
for role in ('head','body'):
    n=ns[r['source_role_names'][role]];m=g.doc['meshes'][n['mesh']];p=m['primitives'][0];a=p['attributes'];v=ac(a['POSITION']);j=ac(a['JOINTS_0']);w=ac(a['WEIGHTS_0']);d={k:ac(x['POSITION'])for k,x in zip(m.get('extras',{}).get('targetNames',[]),p.get('targets',[]),strict=True)};source_targets[role]=list(d);mp=r['source_raw_vertex_to_continuous'][role];need(len(mp)==len(v),'Source raw mapping row count changed');err=0.
    for i,gi in enumerate(mp):
        if gi is None:continue
        err=max(err,(mesh.vertices[gi].co-xyz(v[i])).length);need(err<=1e-6,'Actual retained original source POSITION changed');sw={palette[k]:q for k,q in zip(j[i],w[i])if q>0};need(vw(o,gi)==sw,'Actual retained original source skin changed')
        for name,vals in d.items():need((mesh.vertices[gi].co+sk(o,name,gi)-xyz(v[i])-xyz(vals[i])).length<=1e-6,'Actual retained source morph endpoint changed '+role+' '+name)
    ix=[x[0]for x in ac(p['indices'])];uv=ac(a['TEXCOORD_0']);source_tris=[tuple(ix[i:i+3])for i in range(0,len(ix),3)]
    for ti in r['source_retained_triangles'][role]:
        rawids=source_tris[ti];actual_ids=tuple(mp[i]for i in rawids);poly=mesh.polygons[cursor];need(tuple(poly.vertices)==actual_ids,'Retained original source triangle order/lineage changed');cursor+=1
        for li,rawid in zip(poly.loop_indices,rawids):
            actual=mesh.uv_layers.active.data[li].uv;u,vv=uv[rawid];source_uv_error=max(source_uv_error,abs(actual.x-u),abs(actual.y-(1.-vv)))
    source_errors[role]=err
need(source_uv_error<2e-7,'Original retained source UV corner changed')
# Actual original hidden source mesh objects supply a separate posed lineage
# control. Correspondence chosen from exact old source coordinates (body UV
# duplicates have identical old weights/morphs), not guessed mesh numbering.
old_refs={};old_to_global={}
for role in ('head','body'):
    obj=bpy.data.objects['SOURCE_'+r['source_role_names'][role]];obj.hide_set(False);old_refs[role]=obj
    n=ns[r['source_role_names'][role]];p=g.doc['meshes'][n['mesh']]['primitives'][0];pos=[xyz(v)for v in ac(p['attributes']['POSITION'])];tree=KDTree(len(obj.data.vertices))
    for i,q in enumerate(obj.data.vertices):tree.insert(obj.matrix_world@q.co,i)
    tree.balance();pairs=[]
    for i,gi in enumerate(r['source_raw_vertex_to_continuous'][role]):
        if gi is None:continue
        _,j,err=tree.find(pos[i]);need(err<=2e-6,'Actual original hidden source correspondence changed');pairs.append((j,gi))
    old_to_global[role]=pairs

# Independently compare actual source canonical selected seam rows, actual
# duplicate piece positions/weights/shape endpoints, actual stored loop normals.
seam_rows=[];normal_error=0.;allkeys=[k.name for k in mesh.shape_keys.key_blocks if k.name!='Basis'];mesh_keys=set(allkeys)
actual_role_ids={k:{q.value for q in p.data.attributes['ART_SewnGlobalVertex'].data}for k,p in pieces.items()}
need(set.union(*actual_role_ids.values())==set(range(len(mesh.vertices)))and not actual_role_ids['head']&actual_role_ids['body'],'Actual semantic canonical union/cross ownership mismatch')
for seam in r['explicit_seams']:
    a,b=seam['roles'];need({x['continuous_vertex']for x in seam['vertices']}==actual_role_ids[a]&actual_role_ids[b],'Actual semantic overlap differs from explicit welded seam')
for seam in r['explicit_seams']:
    for row in seam['vertices']:
        i=row['continuous_vertex'];need(tuple(mesh.vertices[i].co)==tuple(row['position'])and vw(o,i)=={k:f32(w)for k,w in row['weights'].items()},'Actual continuous seam exact IEEE f32 canonical position/weights mismatch')
        for role,j in row['semantic_vertices'].items():
            p=pieces[role];need(p.data.attributes['ART_SewnGlobalVertex'].data[j].value==i and tuple(p.data.vertices[j].co)==tuple(mesh.vertices[i].co)and vw(p,j)==vw(o,i),'Actual semantic duplicate seam geometry/skin changed')
            for k in allkeys:need((sk(p,k,j)-sk(o,k,i)).length<=1e-7 and (sk(o,k,i)-Vector(row['morph_deltas'][k])).length<=1e-6,'Actual semantic duplicate seam morph discrepancy '+k)
            # Blender may quantize imported custom corner normal encoding;
            # exact canonical intended normal is shared in receipt, actual
            # DCC evaluated local corner normal direction independently checked.
            for loop in p.data.loops:
                if loop.vertex_index==j:
                    nn=p.data.corner_normals[loop.index].vector;normal_error=max(normal_error,(nn-Vector(row['normal'])).length)
        seam_rows.append(row)
need(normal_error<.003,'Actual semantic seam normal quantization/continuity mismatch')
# All appropriate source expression keys stay present; neck must not acquire
# unbound dynamic smile rows because actual source cut endpoint smile zero.
need(set(pieces['head'].data.shape_keys.key_blocks.keys())>=set(source_targets['head'])and set(pieces['body'].data.shape_keys.key_blocks.keys())>=set(source_targets['body']),'Original named semantic targets missing')
need(not any(k.startswith('FATE_EXP_')for k in pieces['neck'].data.shape_keys.key_blocks.keys()),'New neck dynamic expression unbound')
# Actual evaluated DCC geometries, stable same-source pose coincidence.
def geo(obj):
    ev=obj.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[ev.matrix_world@q.co for q in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];ev.to_mesh_clear();return v,t
def keys(obj,w):
    if obj.data.shape_keys:
        for k in obj.data.shape_keys.key_blocks:k.value=w.get(k.name,0.)
external=[x for x in bpy.context.scene.objects if x.type=='MESH'and (x.name.startswith(('Fate_Hair_Cap_','Fate_BackLock_','Fate_SideLock_','Fate_Fringe_','Fate_Original_Collar_','Fate_Original_Bow_'))or x.name=='Fate_Original_Tailored_Vest')]
face_eyes=[x for x in bpy.context.scene.objects if x.type=='MESH'and x.name.startswith(('Fate_UpperLid_','Fate_LowerLid_','Fate_EyelidSkin_'))];need(len(face_eyes)==8,'Actual original true blink eye/lid owners missing');mouth=bpy.data.objects['Fate_MouthLine'];need(mouth.data.shape_keys and 'FATE_EXP_Smile'in mouth.data.shape_keys.key_blocks,'Actual original second genuine smile owner missing')
# Source historical eyelid clearance/coverage exact. DCC original eye/lid
# and mouth owners independently compare actual source positions and true
# shape endpoints; no generated blink or hidden old face geometry.
source_blink=verify_original_blink(source.read_bytes());eye_errors={}
def nearest(expected,actual):
    need(len(expected)==len(actual),'Original actual eye/ink vertex count changed');tree=KDTree(len(actual))
    for i,p in enumerate(actual):tree.insert(p,i)
    tree.balance();used=set();err=0.
    for v in expected:
        q=next((x for x in sorted(tree.find_range(v,2e-6),key=lambda v:(v[2],v[1]))if x[1]not in used),None);need(q is not None,'Original actual eye/ink source vertex correspondence changed');used.add(q[1]);err=max(err,q[2])
    return err
for eye in face_eyes+[mouth,bpy.data.objects['Fate_Eye_Surface_L'],bpy.data.objects['Fate_Eye_Surface_R']]:
    n=ns[eye.name];m=g.doc['meshes'][n['mesh']];p=m['primitives'][0];pos=[xyz(v)for v in ac(p['attributes']['POSITION'])];err={'basis':nearest(pos,[eye.matrix_world@q.co for q in eye.data.vertices])}
    for label,t in zip(m.get('extras',{}).get('targetNames',[]),p.get('targets',[]),strict=True):
        old=[xyz(q)for q in ac(t['POSITION'])];key=eye.data.shape_keys.key_blocks.get(label)if eye.data.shape_keys else None;need(key is not None,'Original genuine source morph owner missing '+eye.name+' '+label);err[label]=nearest([v+d for v,d in zip(pos,old)],[eye.matrix_world@q.co for q in key.data])
    eye_errors[eye.name]=err

bridge_ids={i for i,q in enumerate(r['source_provenance'])if q['role']=='artist_bridge'};bridge_tri_ids={i for i,t in enumerate(tri)if any(x in bridge_ids for x in t)};need(len(bridge_tri_ids)==r['bridge_triangles'],'Actual artist bridge triangle ownership mismatch')
# Source actual old body self pairs can exist independently of new seam;
# report unrelated source non-target self separately, no hidden whole-body
# acceptance. Every actual bridge-involved contact is strictly zero.
rest,t=geo(o);need(t==tri,'Actual DCC triangle order changed');cross=[(rest[b]-rest[a]).cross(rest[c]-rest[a])for a,b,c in t];areas=[q.length for q in cross];bone_weights=[]
for a,b,c in t:
    ww={}
    for i in (a,b,c):
        for k,v in vw(o,i).items():ww[k]=ww.get(k,0.)+v/3.
    bone_weights.append(ww)
retained_roles=['head']*len(r['source_retained_triangles']['head'])+['body']*len(r['source_retained_triangles']['body'])+['bridge']*r['bridge_triangles'];need(len(retained_roles)==len(tri),'Actual topology lineage count mismatch')
poses={'neutral':{},'head_yaw':{'Fate_Head':(0,0,20)},'head_pitch':{'Fate_Head':(15,0,0)},'head_other':{'Fate_Head':(-12,0,-18)},'neck_tilt':{'Fate_Neck':(8,0,10),'Fate_Head':(0,0,-10)},'chest_lean':{'Fate_Chest':(15,0,0)}};cases=[];rig_base=rig.matrix_world.to_3x3();rig_inv=rig_base.inverted();seam_max=0.;retained_pose_max=0.;bridge_fail=0;external_fail=0;orientation_fail=0;unrelated_max=0;cross_retained_fail=0
for vals in list(product((0.,1.),repeat=3))+[(.5,.5,.5)]:
    for bodyw in (0.,1.):
        for name,pose in poses.items():
            w=dict(zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals));w.update({k:bodyw for k in source_targets['body']})
            for p in [o]+list(pieces.values())+external+list(old_refs.values()):keys(p,w)
            for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(a)for a in pose.get(b.name,(0,0,0)))
            bpy.context.view_layer.update();v,t=geo(o);need(t==tri,'Actual pose topology changed');pg={k:geo(p)[0]for k,p in pieces.items()};gap=max((v[row['continuous_vertex']]-pg[role][j]).length for row in seam_rows for role,j in row['semantic_vertices'].items());seam_max=max(seam_max,gap);oldv={k:geo(p)[0]for k,p in old_refs.items()};retained_err=max((v[gi]-oldv[k][j]).length for k,pairs in old_to_global.items()for j,gi in pairs);retained_pose_max=max(retained_pose_max,retained_err)
            tv=BVHTree.FromPolygons(v,t,all_triangles=True);selfpairs={(a,b)for a,b in tv.overlap(tv)if a<b and not set(t[a])&set(t[b])};bridgepairs={(a,b)for a,b in selfpairs if a in bridge_tri_ids or b in bridge_tri_ids};crosspairs={(a,b)for a,b in selfpairs-bridgepairs if retained_roles[a]!=retained_roles[b]};cross_retained_fail+=len(crosspairs);unrelated_max=max(unrelated_max,len(selfpairs-bridgepairs-crosspairs));bridge_fail+=len(bridgepairs)
            bridge_tree=BVHTree.FromPolygons(v,[t[i]for i in sorted(bridge_tri_ids)],all_triangles=True);hits={}
            for p in external:
                pv,pt=geo(p);n=len(bridge_tree.overlap(BVHTree.FromPolygons(pv,pt,all_triangles=True)))
                if n:hits[p.name]=n
            external_fail+=sum(hits.values());trans={k:rig_base@rig.pose.bones[k].matrix.to_3x3()@rig.data.bones[k].matrix_local.to_3x3().inverted()@rig_inv for k in ('Fate_Head','Fate_Neck')};mn_area=1.;mn_orient=1.;bad=0
            for i in bridge_tri_ids:
                a,b,c=t[i];q=(v[b]-v[a]).cross(v[c]-v[a]);area=q.length/areas[i];expect=sum((trans[k]@cross[i].normalized()*x for k,x in bone_weights[i].items()),Vector());orient=q.normalized().dot(expect.normalized())if q.length and expect.length else -1.;mn_area=min(mn_area,area);mn_orient=min(mn_orient,orient);bad+=area<.15 or orient<=.15
            orientation_fail+=bad;cases.append({'identity':vals,'body_weight':bodyw,'pose':name,'actual_semantic_seam_gap_m':gap,'actual_retained_original_pose_error_m':retained_err,'bridge_nonadjacent_self_pairs':len(bridgepairs),'retained_cross_role_pairs':len(crosspairs),'other_original_same_role_pairs':len(selfpairs-bridgepairs-crosspairs),'bridge_external_pairs':hits,'min_area_ratio':mn_area,'min_bone_relative_orientation':mn_orient,'orientation_failures':bad})
# Actual genuine expression state toggles on unchanged original eyes plus
# original smile above cut; verify canonical shared seam still coincides
# through actual DCC evaluation, no fake blink or inferred new owners.
expression_cases=[]
for b in rig.pose.bones:b.rotation_euler=(0,0,0)
for blink in (0.,.25,.5,.75,1.):
    for smile in (0.,.5,1.):
        w={'FATE_EXP_Blink':blink,'FATE_EXP_Smile':smile}
        for p in [o]+list(pieces.values())+face_eyes+[mouth]:keys(p,w)
        bpy.context.view_layer.update();v,_=geo(o);pg={k:geo(p)[0]for k,p in pieces.items()};gap=max((v[row['continuous_vertex']]-pg[role][j]).length for row in seam_rows for role,j in row['semantic_vertices'].items());seam_max=max(seam_max,gap);expression_cases.append({'blink':blink,'smile':smile,'actual_semantic_seam_gap_m':gap})
strict=len(cases)==108 and len(expression_cases)==15 and seam_max<=1e-6 and retained_pose_max<=2e-6 and not(bridge_fail or cross_retained_fail or external_fail or orientation_fail)
# Full source identity/expression coverage is a separate optional extended
# gate only after the first actual written source pose/contact gate passes.
# Every state independently sets actual original shape keys on the sewn
# mesh and corresponding named semantic pieces, original mouth/lid owners.
extra={'face':[],'body':[],'combined':[]};actual_blink={};extra_fail=0
if extended and strict:
    identities=list(product((0.,1.),repeat=3))+[(.5,.5,.5)];zeros=(0.,0.,0.);allstates=[]
    for ids in identities:
        for smile in (0.,.5,1.):
            for blink in (0.,.125,.25,.375,.5,.625,.75,.875,1.):allstates.append(('face',ids,zeros,smile,blink))
    for bodyid in identities:allstates.append(('body',zeros,bodyid,0.,0.))
    for ids in identities:
        for bodyid in identities:allstates.append(('combined',ids,bodyid,0.,0.))
    for bone in rig.pose.bones:bone.rotation_euler=(0,0,0)
    for group,ids,bodyid,smile,blink in allstates:
        w=dict(zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),ids));w.update(dict(zip(('FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'),bodyid)));w.update({'FATE_EXP_Blink':blink,'FATE_EXP_Smile':smile})
        for p in [o]+list(pieces.values())+face_eyes+[mouth]+external+list(old_refs.values()):keys(p,w)
        bpy.context.view_layer.update();v,t=geo(o);pg={k:geo(p)[0]for k,p in pieces.items()};gap=max((v[row['continuous_vertex']]-pg[role][j]).length for row in seam_rows for role,j in row['semantic_vertices'].items());seam_max=max(seam_max,gap);oldv={k:geo(p)[0]for k,p in old_refs.items()};retained_err=max((v[gi]-oldv[k][j]).length for k,pairs in old_to_global.items()for j,gi in pairs);retained_pose_max=max(retained_pose_max,retained_err)
        tv=BVHTree.FromPolygons(v,t,all_triangles=True);pairs={(a,b)for a,b in tv.overlap(tv)if a<b and not set(t[a])&set(t[b])};bp={(a,b)for a,b in pairs if a in bridge_tri_ids or b in bridge_tri_ids};xp={(a,b)for a,b in pairs-bp if retained_roles[a]!=retained_roles[b]};bt=BVHTree.FromPolygons(v,[t[i]for i in sorted(bridge_tri_ids)],all_triangles=True);hits={}
        for p in external:
            pv,pt=geo(p);n=len(bt.overlap(BVHTree.FromPolygons(pv,pt,all_triangles=True)))
            if n:hits[p.name]=n
        bad=0;amin=1.;omin=1.
        for i in bridge_tri_ids:
            a,b,c=t[i];q=(v[b]-v[a]).cross(v[c]-v[a]);area=q.length/areas[i];ori=q.normalized().dot(cross[i].normalized())if q.length else -1.;amin=min(amin,area);omin=min(omin,ori);bad+=area<.15 or ori<=.15
        if blink not in actual_blink:
            data={};probes=np.array([[1/3,1/3,1/3],[.5,.25,.25],[.25,.5,.25],[.25,.25,.5]])
            for side in ('L','R'):
                ev,ei=geo(bpy.data.objects['Fate_Eye_Surface_'+side]);ev=np.array([(q.x,q.z,-q.y)for q in ev]);ei=np.array(ei,dtype=int);ia=float(np.abs(projected_area(ev,ei)).sum());coverage=0.;margin=1.;orient=True
                for part in ('Upper','Lower'):
                    lv,li=geo(bpy.data.objects['Fate_EyelidSkin_'+part+'_'+side]);lv=np.array([(q.x,q.z,-q.y)for q in lv]);li=np.array(li,dtype=int);areas2=projected_area(lv,li);orient=orient and bool((areas2>0).all());coverage+=float(areas2.sum());samples=np.einsum('pk,fkc->fpc',probes,lv[li]).reshape(-1,3)
                    try:depth=depth_at(samples,ev,ei);margin=min(margin,float((samples[:,2]-depth).min()))
                    except ValueError:margin=-1.
                ratio=coverage/ia;data[side]={'coverage_ratio':ratio,'minimum_iris_clearance_m':margin,'positive_orientation':orient,'pass':orient and abs(ratio-(.1+.9*blink))<1e-4 and margin>=.000248}
            actual_blink[blink]=data
        ok=gap<=1e-6 and retained_err<=2e-6 and not(bp or xp or hits or bad)and all(q['pass']for q in actual_blink[blink].values());extra_fail+=not ok;extra[group].append({'head_identity':ids,'body_identity':bodyid,'smile':smile,'blink':blink,'semantic_seam_gap_m':gap,'retained_original_pose_error_m':retained_err,'bridge_self_pairs':len(bp),'retained_cross_role_pairs':len(xp),'bridge_external_pairs':hits,'orientation_failures':bad,'min_area_ratio':amin,'min_orientation':omin,'pass':ok})
extended_pass=extended and strict and not extra_fail and [len(extra[k])for k in ('face','body','combined')]==[243,9,81]
result={'schema':1,'kind':'actual_original_v3_sewn_source_pose_review','source_glb_sha256':sha(source),'editable_blender_sha256':sha(blend),'actual_continuous_topology':{'vertices':len(mesh.vertices),'triangles':len(tri),'one_connected':True,'only_original_eye_boundaries':sorted(bcounts)},'actual_semantic_topologies':semantic_topologies,'actual_continuous_vertex_link_single_fan':True,'exact_retained_source_position_error_m':source_errors,'retained_source_uv_corner_max_error':source_uv_error,'actual_original_historical_blink_source_gate':True,'actual_original_eye_ink_source_correspondence_errors_m':eye_errors,'original_historical_blink_source_receipt':source_blink,'actual_semantic_seam_normal_max_delta':normal_error,'actual_seam_vertex_rows':len(seam_rows),'exact_ieee_f32_artist_weight_serialization':True,'actual_max_pose_seam_gap_m':seam_max,'actual_max_retained_original_pose_error_m':retained_pose_max,'pose_cases':cases,'expression_cases':expression_cases,'new_bridge_nonadjacent_self_pairs':bridge_fail,'retained_cross_role_nonadjacent_pairs':cross_retained_fail,'bridge_external_pairs':external_fail,'bridge_orientation_failures':orientation_fail,'other_original_surface_pairs_max':unrelated_max,'first_sewn_source_gate':strict,'extended_required':True,'extended_executed':extended and strict,'actual_extended_identity_expression_cases':extra,'actual_extended_historical_blink':actual_blink,'extended_failures':extra_fail,'full_sewn_source_gate':extended_pass,'physical_native_bound':False,'signed_runtime':False,'visual_accepted':False}
with out.open('x')as f:json.dump(result,f,indent=2);f.write('\n')
print('Actual first sewn source gate',strict,'extended gate',extended_pass,'108 actual poses,15 genuine expression states, max seam gap',seam_max,'bridge/self/external/orientation',bridge_fail,external_fail,orientation_fail,'old nonbridge pairs max',unrelated_max)
