"""Direct artist rest sculpt on the already-sewn actual original DCC mesh.
Selected actual bridge vertices only; old source and attachment rings
pinned. Existing semantic topology/weights/UV and true morph delta intent
preserved. Source rest diagnostic before new pose/contact gate.
"""
import bpy,bmesh,sys,json,hashlib,math,copy,shutil,struct
from pathlib import Path
from mathutils import Vector
source,cage,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
d=json.loads(cage.read_text());r=json.loads((source/'sewn-study-receipt.json').read_text());contact=json.loads((source/'extended-pose-review.json').read_text());blend=source/'artist-sewn-continuous.blend';phys=source/'physical-contact-source.json'
need(d['schema']==1 and d['kind']=='original_sewn_direct_artist_rest_sculpt' and r['kind']=='unsigned_artist_sewn_original_v3_source_study' and not r['native_bound']and not r['signed_runtime'] and contact['full_sewn_source_gate'] and d['source_editable_blender_sha256']==r['editable_blender_sha256']==sha(blend)==contact['editable_blender_sha256'] and d['source_study_receipt_sha256']==sha(source/'sewn-study-receipt.json')and d['source_extended_pose_receipt_sha256']==sha(source/'extended-pose-review.json')and r['physical_contact_reference_sha256']==sha(phys),'Exact prior full source gate-passed A05 artist joint required')
need(not out.exists()and out.parent.is_dir()and not out.resolve().is_relative_to(source.resolve()),'Separate fresh artist rest sculpt output')
bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False);o=bpy.data.objects[r['continuous_node']];mesh=o.data;pieces={k:bpy.data.objects[v['node']]for k,v in r['semantic_pieces'].items()}
need(len(mesh.vertices)==r['vertices'] and [q.value for q in mesh.attributes['ART_SewnGlobalVertex'].data]==list(range(len(mesh.vertices))),'Actual source continuous vertex lineage differs')
old=[v.co.copy()for v in mesh.vertices];lookup={(q['loop'],q['ordinal']):i for i,q in enumerate(r['source_provenance'])if q['role']=='artist_bridge'};counts={k:1+max(j for name,j in lookup if name==k)for k,j in lookup};frac=d['selected_anterior_fraction'];need(type(frac)in (int,float)and .2<=frac<=.35,'Bounded artist anterior surface selection required')
selected={i for (loop,ordinal),i in lookup.items()if min(ordinal,counts[loop]-ordinal)<=frac*counts[loop]};anchors={}
for row in d['anchors']:
    ix=(row['loop'],row['ordinal']);need(ix in lookup,'Actual artist bridge anchor missing');i=lookup[ix];q=Vector(row['xyz']);need(i in selected and i not in anchors and all(math.isfinite(x)for x in q)and(q-old[i]).length<=.02,'Invalid artist actual direct handle');anchors[i]=q
need(len(anchors)>=20 and len(selected)>len(anchors),'Explicit artist handles and surrounding smooth surface required')
# Actual local Blender BMesh sculpt operation, not any newly generated
# coordinates or new topology. Original cut/body ring, rear bridge and artist
# handles are pinned throughout standard mesh smoothing; editable direct
# new rest deformation is retained with explicit original vertex lineage.
bm=bmesh.new();bm.from_mesh(mesh);bm.verts.ensure_lookup_table();need(len(bm.verts)==len(old),'Actual source BMesh inventory changed')
for i,q in anchors.items():bm.verts[i].co=q
iters=d['smooth_iterations'];factor=d['smooth_factor'];need(type(iters)is int and 1<=iters<=12 and 0<factor<=.7,'Bounded explicit artist smoothing required');active=[bm.verts[i]for i in sorted(selected-set(anchors))]
for _ in range(iters):bmesh.ops.smooth_vert(bm,verts=active,factor=factor,use_axis_x=True,use_axis_y=True,use_axis_z=True)
new=[q.co.copy()for q in bm.verts];bm.free();need(all(tuple(new[i])==tuple(old[i])for i in range(len(old))if i not in selected)and all(tuple(new[i])==tuple(q)for i,q in anchors.items()),'Pinned source/artist handle moved')
delta=[q-p for p,q in zip(old,new)];changed={i for i,x in enumerate(delta)if x.length>1e-8};need(changed and changed<=selected and .003<=max(x.length for x in delta)<=.02,'Artist direct edit displacement invalid')
# Actual source topology/UV/weights and morph delta intent independent
# snapshots. Only rest delta is transported identically to every existing
# source target on continuous and named piece duplicate vertices.
objects={'continuous':o,**pieces};old_norm={};preserve={};old_keys={}
def topology_digest(obj):
    m=obj.data;m.calc_loop_triangles();h=hashlib.sha256()
    for t in m.loop_triangles:h.update(struct.pack('<3I',*t.vertices))
    for uv in m.uv_layers.active.data:h.update(struct.pack('<2f',*uv.uv))
    for v in m.vertices:
        for q in sorted(v.groups,key=lambda x:x.group):h.update(struct.pack('<If',q.group,q.weight))
    return h.hexdigest()
for name,obj in objects.items():
    preserve[name]=topology_digest(obj);old_norm[name]=[n.vector.copy()for n in obj.data.corner_normals];keys=obj.data.shape_keys.key_blocks;old_keys[name]={k.name:[q.co.copy()-keys[0].data[i].co for i,q in enumerate(k.data)]for k in keys};ids=[q.value for q in obj.data.attributes['ART_SewnGlobalVertex'].data]
    for key in keys:
        for i,gi in enumerate(ids):
            if gi in changed:key.data[i].co=key.data[i].co+delta[gi]
    for i,v in enumerate(obj.data.vertices):v.co=keys[0].data[i].co
    obj.data.update();need(topology_digest(obj)==preserve[name],'Actual topology/UV/skin changed during artist sculpt')
# Shared smooth source normal direction recompute only actual edited
# bridge and adjacent incident retained seam vertices. Existing old source
# corner normal vectors on unaffected topology are retained as DCC inputs.
mesh.calc_loop_triangles();affected=set(changed)
for t in mesh.loop_triangles:
    if any(i in changed for i in t.vertices):affected.update(t.vertices)
acc={i:Vector()for i in affected}
for t in mesh.loop_triangles:
    a,b,c=t.vertices;cross=(mesh.vertices[b].co-mesh.vertices[a].co).cross(mesh.vertices[c].co-mesh.vertices[a].co);need(cross.length>1e-10,'Actual direct sculpt produced degenerate geometry')
    for i in (a,b,c):
        if i in acc:acc[i]+=cross
normals={i:q.normalized()for i,q in acc.items()};need(all(q.length>.99 for q in normals.values()),'Invalid sculpt shared seam normals')
normal_errors={};morph_errors={}
for name,obj in objects.items():
    m=obj.data;ids=[q.value for q in m.attributes['ART_SewnGlobalVertex'].data];rows=[normals[ids[loop.vertex_index]]if ids[loop.vertex_index]in affected else old_norm[name][loop.index]for loop in m.loops];m.normals_split_custom_set(rows);m.update();normal_errors[name]=max(((n.vector-old_norm[name][i]).length for i,n in enumerate(m.corner_normals) if ids[m.loops[i].vertex_index]not in affected),default=0.);keys=m.shape_keys.key_blocks;morph_errors[name]=max(((k.data[i].co-keys[0].data[i].co-old_keys[name][k.name][i]).length for k in keys for i in range(len(m.vertices))),default=0.);need(morph_errors[name]<=1e-6,'Existing authored source delta changed beyond f32 rest transport')
# Actual duplicate semantic pieces still share exact Blender stored rest
# position and weights at all canonical seams, direct shape delta intent
# unchanged to the original proven source. Preserve source body/rig/UV.
rr=copy.deepcopy(r)
for seam in rr['explicit_seams']:
    for row in seam['vertices']:
        gi=row['continuous_vertex'];row['position']=list(mesh.vertices[gi].co)
        if gi in affected:row['normal']=list(normals[gi])
        for role,local in row['semantic_vertices'].items():need(tuple(pieces[role].data.vertices[local].co)==tuple(mesh.vertices[gi].co),'Actual semantic seam direct artist edit mismatch')
need(sha(blend)==d['source_editable_blender_sha256'],'Original artist source changed')
out.mkdir();bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(out/'artist-sewn-continuous.blend'));shutil.copyfile(phys,out/'physical-contact-source.json')
delta_receipt={'schema':1,'kind':'actual_direct_artist_sculpt_delta','source_editable_blender_sha256':sha(blend),'artist_sculpt_definition_sha256':sha(cage),'actual_changed_bridge_vertices':len(changed),'actual_pinned_vertices':len(old)-len(selected),'actual_explicit_handles':len(anchors),'actual_max_displacement_m':max(x.length for x in delta),'actual_existing_morph_delta_roundoff_m':morph_errors,'actual_unaffected_dcc_corner_normal_encoding_max_delta':normal_errors,'exact_topology_uv_skin_hashes':preserve,'affected_normal_vertices':sorted(affected),'vertex_deltas':[{'continuous_vertex':i,'old':list(old[i]),'new':list(new[i]),'delta':list(delta[i])}for i in sorted(changed)],'visual_accepted':False,'signed_runtime':False}
(out/'artist-sculpt-delta.json').write_text(json.dumps(delta_receipt,indent=2)+'\n')
rr.update({'editable_blender_sha256':sha(out/'artist-sewn-continuous.blend'),'direct_artist_sculpt':True,'prior_source_receipt_sha256':sha(source/'sewn-study-receipt.json'),'prior_actual_extended_pose_receipt_sha256':sha(source/'extended-pose-review.json'),'artist_sculpt_definition_sha256':sha(cage),'artist_sculpt_delta_receipt_sha256':sha(out/'artist-sculpt-delta.json'),'physical_contact_reference_sha256':sha(out/'physical-contact-source.json'),'independent_pose_gate':False,'native_bound':False,'signed_runtime':False,'visual_accepted':False})
(out/'sewn-study-receipt.json').write_text(json.dumps(rr,indent=2)+'\n');print('Actual direct artist sculpt',len(changed),'bridge vertices, pinned original, source rest only pending review')
