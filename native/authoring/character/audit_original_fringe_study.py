"""Independent strict review of two authored original front fringe panels.
No visual approval, no signing, no mutation of source or artist cage.
"""
import bpy,sys,json,math,hashlib,bmesh,copy
from pathlib import Path
from itertools import product
from mathutils.bvhtree import BVHTree
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB,report
source,study,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,message):
    if not ok:raise ValueError(message)
receipt=json.loads((study/'study-receipt.json').read_text())
need(receipt['kind']=='unsigned_unaccepted_artist_fringe_study' and not receipt['signed_runtime'] and
     receipt['source_glb_sha256']==sha(source/'candidate.glb') and receipt['source_blend_sha256']==sha(source/'applied-study.blend') and receipt['source_contact_sha256']==sha(source/'contact-review.json') and
     receipt['study_glb_sha256']==sha(study/'candidate.glb') and receipt['applied_blend_sha256']==sha(study/'applied-study.blend'),
     'Exact independent source and applied study required')
need(not out.exists() and not out.is_symlink(),'Choose new review receipt')
old=set(receipt['old_hair_roles']);new=receipt['new_hair_node']
need(old=={f'Fate_Fringe_{i:02}'for i in range(7)} and
    new=='Fate_Hair_AsymmetricFringe_Study','Explicit hair-only replacement roles required')
def access(g,i):
    a=g.doc['accessors'][i];n,c,r=g.accessor(i,a['type'],[a['componentType']],morph='sparse'in a)
    return n,c,list(r)
def nodes(g):
    ns={n['name']:n for n in g.doc['nodes']};need(len(ns)==len(g.doc['nodes']),'Node names must be unique');return ns
def mesh(g,n):
    return [(g.doc['materials'][q['material']]['name'],{k:access(g,i) for k,i in q['attributes'].items()},access(g,q['indices']),
        [{k:access(g,i)for k,i in t.items()}for t in q.get('targets',[])])for q in g.doc['meshes'][n['mesh']]['primitives']]
def transform(g,n):
    # Numeric child indexes can change when explicitly replacing hair nodes;
    # protect actual non-hair names, hierarchy and every transform.
    d={k:v for k,v in n.items()if k not in ('mesh','children','skin')}
    d['children']=[g.doc['nodes'][i]['name']for i in n.get('children',[])if g.doc['nodes'][i]['name']not in old|{new}]
    if 'skin'in n:d['skin_joints']=[g.doc['nodes'][i]['name']for i in g.doc['skins'][n['skin']]['joints']]
    return d
def image(g,i):
    meta=g.doc['images'][i];_,off,size=g.view(meta['bufferView'])
    return {'meta':{k:v for k,v in meta.items()if k!='bufferView'},'sha256':hashlib.sha256(g.buf[off:off+size]).hexdigest()}
def texture(g,i):
    t=g.doc['textures'][i]
    return {'meta':{k:v for k,v in t.items()if k not in ('source','sampler')},
            'image':image(g,t['source']),'sampler':g.doc['samplers'][t['sampler']]if 'sampler'in t else None}
def materials(g):
    # Merging hair nodes changes exporter visitation order. Compare complete
    # named material fields and resolved texture/image bytes/sampler metadata,
    # never equate numeric texture indexes from different GLB revisions.
    out={}
    def normalize(container,k):
        if k in container:
            entry=container[k];entry['resolved_texture']=texture(g,entry.pop('index'))
    for m in g.doc['materials']:
        d=copy.deepcopy(m);need(d['name']not in out,'Duplicate material name')
        for k in ('normalTexture','occlusionTexture','emissiveTexture'):normalize(d,k)
        for k in ('baseColorTexture','metallicRoughnessTexture'):normalize(d.get('pbrMetallicRoughness',{}),k)
        out[d['name']]=d
    return out
def images(g):
    return sorted([json.dumps(image(g,i),sort_keys=True)for i in range(len(g.doc['images']))])
def textures(g):
    return sorted([json.dumps(texture(g,i),sort_keys=True)for i in range(len(g.doc['textures']))])
base_raw=(source/'candidate.glb').read_bytes();new_raw=(study/'candidate.glb').read_bytes();a,b=GLB(base_raw),GLB(new_raw)
an,bn=nodes(a),nodes(b);need(set(an)-set(bn)==old and set(bn)-set(an)=={new},'Unexpected non-target node role change')
for name in set(an)&set(bn):
    x,y=an[name],bn[name];need(transform(a,x)==transform(b,y),'Non-target node/rig transform changed: '+name)
    if 'mesh'in x:need(mesh(a,x)==mesh(b,y),'Non-target vertex/morph/material-role stream changed: '+name)
need(materials(a)==materials(b) and textures(a)==textures(b) and images(a)==images(b),'Unrelated material/texture/image change')
need(len(a.doc['skins'])==len(b.doc['skins']),'Skin count changed')
for sa,sb in zip(a.doc['skins'],b.doc['skins']):
    need([a.doc['nodes'][i]['name']for i in sa['joints']]==[b.doc['nodes'][i]['name']for i in sb['joints']] and
         access(a,sa['inverseBindMatrices'])==access(b,sb['inverseBindMatrices']),'Original joint palette or inverse binds changed')
need(report(new_raw)['checks_pass'],'Native original GLB preflight rejected study')

bpy.ops.wm.open_mainfile(filepath=str(study/'applied-study.blend'),use_scripts=False)
rig=bpy.data.objects['Fate_HeadRig_v01'];cap=bpy.data.objects['Fate_Hair_Cap_Original'];head=bpy.data.objects['Fate_Head_Base_v01'];hair=bpy.data.objects[new]
old_layers=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Hair_Cap_Original','Fate_Hair_BackSideShell_Study'))]
skin=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Head_Base','Fate_Neck_Interface','Fate_Ear_','Fate_Eye_Surface',
    'Fate_UpperLid','Fate_LowerLid','Fate_Brow','Fate_BaseBody','Fate_Original_Collar','Fate_Original_Tailored_Vest'))]
body=[o for o in skin if o.data.shape_keys and any(k.name.endswith(('Waist','Shoulder','LegBuild'))for k in o.data.shape_keys.key_blocks)]
def geo(o):
    ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles()
    v=[ev.matrix_world@x.co for x in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];ev.to_mesh_clear()
    return v,t,BVHTree.FromPolygons(v,t,all_triangles=True)
bm=bmesh.new();bm.from_mesh(hair.data);manifold=all(e.is_manifold for e in bm.edges)
seen=set();components=0
for start in bm.verts:
    if start in seen:continue
    components+=1;stack=[start]
    while stack:
        q=stack.pop()
        if q in seen:continue
        seen.add(q);stack.extend(e.other_vert(q)for e in q.link_edges)
connected=components==2 and len(seen)==len(bm.verts);bm.free()
v,t,tree=geo(hair);root=hair.vertex_groups.get('ART_HairRoot_Inner');need(root is not None,'Explicit inner root group lost')
roots=[x.index for x in hair.data.vertices if any(y.group==root.index and y.weight>.99 for y in x.groups)]
need(len(roots)>=8,'Insufficient explicit cap root strip after topology evaluation')
cap_tree=geo(cap)[2]
root_z_min=min(v[i].z for i in roots)
rest_triangles=list(t);rest_cross=[(v[b]-v[a]).cross(v[c]-v[a])for a,b,c in t]
rest_areas=[q.length*.5 for q in rest_cross];rest_normals=[q.normalized()for q in rest_cross]
# Actual subdivided, exported mesh skin weights, not an assumed cage index.
vertex_weights=[]
for point in hair.data.vertices:
    values={hair.vertex_groups[x.group].name:x.weight for x in point.groups if hair.vertex_groups[x.group].name in rig.data.bones and x.weight>1e-6}
    need(bool(values) and abs(sum(values.values())-1.)<1e-4,'Invalid actual posed hair weight normalization')
    vertex_weights.append(values)
triangle_skin=[]
for a,b,c in t:
    w={}
    for i in (a,b,c):
        for bone,amount in vertex_weights[i].items():w[bone]=w.get(bone,0.)+amount/3.
    triangle_skin.append(w)
rig_basis=rig.matrix_world.to_3x3();rig_inverse=rig_basis.inverted()
skin_bones=sorted({k for w in vertex_weights for k in w})
topo={'manifold':manifold,'closed_two_panel_components':components,'vertices':len(v),'triangles':len(t),'root_vertices':len(roots),
      'degenerate':sum((v[b]-v[a]).cross(v[c]-v[a]).length<1e-10 for a,b,c in t),
      'self_overlap':len({(a,b)for a,b in tree.overlap(tree)if a<b and not set(t[a])&set(t[b])})}
# Existing cap overlap at the authored root neighborhood is intentional;
# none of the retained fringe or cap may intersect the lower free curtain.
def retained_layer_pairs(v,t,tree):
    result={}
    for o in old_layers:
        ov,ot,other=geo(o);root_pairs=nonroot_pairs=0
        for a,b in tree.overlap(other):
            # Only cap contact immediately adjacent to actual artist anchor
            # strips is permitted. No wrap contact, no lower cap collision,
            # even if world-space height changes with head pose.
            if o==cap and all(min((v[i]-v[j]).length for j in roots)<=.015 for i in t[a]):root_pairs+=1
            else:nonroot_pairs+=1
        if root_pairs+nonroot_pairs:result[o.name]={'root_zone_pairs':root_pairs,'lower_layer_pairs':nonroot_pairs}
    return result
layer=retained_layer_pairs(v,t,tree)
poses={'neutral':{},'head_yaw':{'Fate_Head':(0,0,20)},'head_pitch':{'Fate_Head':(15,0,0)},'head_other':{'Fate_Head':(-12,0,-18)},
       'neck_tilt':{'Fate_Neck':(8,0,10),'Fate_Head':(0,0,-10)},'chest_lean':{'Fate_Chest':(15,0,0)}}
cases=[]
for vals in list(product((0,1),repeat=3))+[(.5,.5,.5)]:
    for k,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):head.data.shape_keys.key_blocks[k].value=w
    for weight in (0,1):
        for o in body:
            for k in o.data.shape_keys.key_blocks:
                if k.name.endswith(('Waist','Shoulder','LegBuild')):k.value=weight
        for name,pose in poses.items():
            for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(a)for a in pose.get(b.name,(0,0,0)))
            bpy.context.view_layer.update();v,t,tree=geo(hair);ct=geo(cap)[2]
            hit={}
            for o in skin:
                count=len(tree.overlap(geo(o)[2]))
                if count:hit[o.name]=count
            root_gap=max(ct.find_nearest(v[i])[3]*1000 for i in roots)
            # Posed topology/contact proof of the artist weight envelope.
            # Compare areas and actual nonadjacent surface overlaps; root
            # neighborhood is in Head-local space, not a world-Z shortcut.
            need(t==rest_triangles,'Pose changed shell triangle topology')
            posed_cross=[(v[b]-v[a]).cross(v[c]-v[a])for a,b,c in t]
            ratios=[q.length*.5/area for q,area in zip(posed_cross,rest_areas)if area>1e-10]
            # Positive orientation relative to the blended actual bone
            # deformation of each original triangle normal survives ordinary
            # rig rotations; a world-space normal dot alone would be wrong.
            transforms={k:rig_basis@rig.pose.bones[k].matrix.to_3x3()@rig.data.bones[k].matrix_local.to_3x3().inverted()@rig_inverse for k in skin_bones}
            dots=[]
            for q,n,w,area in zip(posed_cross,rest_normals,triangle_skin,rest_areas):
                if area<=1e-10:continue
                expected=sum((transforms[k]@n*value for k,value in w.items()),Vector())
                dots.append(q.normalized().dot(expected.normalized()) if q.length>1e-10 and expected.length>1e-10 else -1.)
            self_pairs=len({(a,b)for a,b in tree.overlap(tree)if a<b and not set(t[a])&set(t[b])})
            lower_pairs=sum(q['lower_layer_pairs']for q in retained_layer_pairs(v,t,tree).values())
            cases.append({'head_shape':vals,'body_weight':weight,'pose':name,'root_gap_max_mm':root_gap,'skin_overlap':hit,
                          'posed_self_overlap':self_pairs,'posed_min_area_ratio':min(ratios),'posed_min_orientation':min(dots),'posed_lower_layer_pairs':lower_pairs})
topo_ok=manifold and connected and not topo['degenerate'] and not topo['self_overlap']
skin_ok=len(cases)==108 and all(not c['skin_overlap'] and c['root_gap_max_mm']<=2.5 for c in cases)
posed_ok=all(not c['posed_self_overlap'] and c['posed_min_area_ratio']>=.15 and c['posed_min_orientation']>.15 and not c['posed_lower_layer_pairs']for c in cases)
lower=sum(x['lower_layer_pairs']for x in layer.values())
result={'version':1,'kind':'artist_fringe_contact_review','study_glb_sha256':receipt['study_glb_sha256'],
        'verified_non_target_streams_exact':True,'native_glb_preflight_verified':True,'topology':topo,
        'retained_old_layer_contacts':layer,'lower_layer_pairs':lower,'cases':cases,'topology_gate':topo_ok,
        'skin_and_root_gate':skin_ok,'posed_shell_gate':posed_ok,'full_hair_contact_gate':topo_ok and skin_ok and posed_ok and lower==0,'visual_accepted':False,'signed_runtime':False}
with out.open('x')as f:json.dump(result,f,indent=2);f.write('\n')
print('Fringe study contact gate',result['full_hair_contact_gate'],'topology',topo_ok,'skin/root',skin_ok,'posed shell',posed_ok,
      'skin pairs',sum(sum(c['skin_overlap'].values())for c in cases),'lower hair pairs',lower,
      'max root gap mm',max(c['root_gap_max_mm']for c in cases))
