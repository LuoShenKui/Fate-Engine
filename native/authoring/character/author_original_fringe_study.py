"""Editable asymmetric front fringe panels on the exact L04 source.
Only two explicit closed quad control cages replace the seven old tube rails.
No runtime signing, artist acceptance, or old vertex-number dependence.
"""
import bpy,sys,json,hashlib,math,bmesh
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,cage,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
r=json.loads((source/'study-receipt.json').read_text());contact=json.loads((source/'contact-review.json').read_text());d=json.loads(cage.read_text())
need(r['kind']=='unsigned_unaccepted_artist_wrap_shell_study' and not r['signed_runtime'] and contact['full_hair_contact_gate'] and
     r['study_glb_sha256']==contact['study_glb_sha256']==sha(source/'candidate.glb')==d['source_glb_sha256'] and r['applied_blend_sha256']==sha(source/'applied-study.blend'), 'Exact contact-passed original wrap source required')
need(d['version']==1 and d['kind']=='artist_editable_asymmetric_fringe_study' and d['role']=='Fate_Hair_Base' and [p['name']for p in d['panels']]==['BroadSweep','NarrowSweep'],'Explicit two-part artist cage required')
need(not out.exists() and out.parent.is_dir() and not out.resolve().is_relative_to(source.resolve()), 'Choose new separate study output')
bpy.ops.wm.open_mainfile(filepath=str(source/'applied-study.blend'),use_scripts=False)
rig=bpy.data.objects['Fate_HeadRig_v01'];cap=bpy.data.objects['Fate_Hair_Cap_Original'];material=bpy.data.materials[d['role']]
e=cap.evaluated_get(bpy.context.evaluated_depsgraph_get());m=e.to_mesh();m.calc_loop_triangles();ct=BVHTree.FromPolygons([e.matrix_world@v.co for v in m.vertices],[tuple(t.vertices)for t in m.loop_triangles],all_triangles=True);e.to_mesh_clear()
old={f'Fate_Fringe_{i:02}'for i in range(7)};need(all(bpy.data.objects.get(n) and bpy.data.objects[n].type=='MESH' for n in old),'Exact original fringe roles required')
# Independently author each explicitly selected material panel. Geometry stays
# editable as two closed quad controls; their root neighborhoods may touch cap
# but may not intersect each other, face or L04 wrap.
vertices=[];faces=[];uv=[];roots=[];edge_creases={};panel_ids=[]
for panel in d['panels']:
    rows=panel['rows'];th=panel['thickness_m'];nr=len(rows);nc=len(rows[0]);n=nr*nc;start=len(vertices)
    need(4<=nr<=16 and 4<=nc<=16 and len(th)==nr and all(len(x)==nc for x in th) and all(.001<=w<=.015 and math.isfinite(w)for x in th for w in x), 'Invalid artist panel thickness')
    need(all(len(row)==nc and all(len(p)==3 and all(math.isfinite(x)for x in p)and -.11<=p[0]<=.11 and -.115<=p[1]<=-.02 and 1.53<=p[2]<=1.67 for p in row)for row in rows),'Invalid explicit front cage')
    need(all(rows[i][j][2]>rows[i+1][j][2]for i in range(nr-1)for j in range(nc)), 'Panel must progress crown to tip')
    for k in ('uv_u','uv_v'):need(len(panel[k])==2 and 0<=panel[k][0]<panel[k][1]<=1,'Invalid artist paint UV range')
    for layer in (0,1):
        for i,row in enumerate(rows):
            for j,p in enumerate(row):
                q=Vector(p)
                if i==0:
                    loc,_,_,_=ct.ray_cast(Vector((q.x,-.3,q.z)),Vector((0,1,0)),.3)
                    need(loc is not None,'Artist root ray misses original cap: '+panel['name']+' '+str(j));q=loc+Vector((0,.0006,0))
                q.y-=layer*th[i][j];vertices.append(tuple(q));uv.append((panel['uv_u'][0]+j/(nc-1)*(panel['uv_u'][1]-panel['uv_u'][0]),panel['uv_v'][0]+i/(nr-1)*(panel['uv_v'][1]-panel['uv_v'][0])));panel_ids.append(panel['name'])
    for layer in (0,1):
        for i in range(nr-1):
            for j in range(nc-1):
                k=start+layer*n+i*nc+j;faces.append((k,k+1,k+nc+1,k+nc))
    boundary=list(range(nc))+[i*nc+nc-1 for i in range(1,nr)]+[n-1-j for j in range(1,nc)]+[i*nc for i in range(nr-2,0,-1)]
    for a,b in zip(boundary,boundary[1:]+boundary[:1]):faces.append((start+a,start+b,start+b+n,start+a+n))
    roots.extend(range(start,start+nc));full_roots=set(range(start,start+nc))|set(range(start+n,start+n+nc));edge_creases.update({i:1. for i in full_roots})
for name in sorted(old):bpy.data.objects.remove(bpy.data.objects[name],do_unlink=True)
name='Fate_Hair_AsymmetricFringe_Study';mesh=bpy.data.meshes.new(name);mesh.from_pydata(vertices,[],faces);mesh.update()
bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(mesh);bm.free();mesh.update()
o=bpy.data.objects.new(name,mesh);bpy.context.scene.collection.objects.link(o);o.parent=rig;mesh.materials.append(material)
for poly in mesh.polygons:poly.use_smooth=True
lay=mesh.uv_layers.new(name='Fate_Hair_Fringe_UV0')
for poly in mesh.polygons:
    for i in poly.loop_indices:lay.data[i].uv=uv[mesh.loops[i].vertex_index]
for panel in d['panels']:
    g=o.vertex_groups.new(name='ART_'+panel['name']);g.add([i for i,x in enumerate(panel_ids)if x==panel['name']],1,'REPLACE')
g=o.vertex_groups.new(name='ART_HairRoot_Inner');g.add(roots,1,'REPLACE');g=o.vertex_groups.new(name='Fate_Head');g.add(list(range(len(vertices))),1,'REPLACE')
cr=mesh.attributes.new('crease_edge','FLOAT','EDGE')
for edge in mesh.edges:
    if all(i in edge_creases for i in edge.vertices):cr.data[edge.index].value=1.
sub=o.modifiers.new('Artist front surface subdivision','SUBSURF');sub.levels=2;sub.render_levels=2
skin=o.modifiers.new('Original head skin','ARMATURE');skin.object=rig
o['FateArtStudy']='UNACCEPTED; independent two-panel contact and actual native 360 review required';o['FateArtTopology']='Two explicit closed quad surface sweeps, shared material role, root anchored to real cap'
out.mkdir();bpy.ops.wm.save_as_mainfile(filepath=str(out/'editable-cage.blend'))
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=sub.name);bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(out/'applied-study.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'candidate.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
need(sha(source/'candidate.glb')==d['source_glb_sha256'] and sha(source/'applied-study.blend')==r['applied_blend_sha256'],'Original source changed')
(out/'study-receipt.json').write_text(json.dumps({'version':1,'kind':'unsigned_unaccepted_artist_fringe_study','source_glb_sha256':r['study_glb_sha256'],'source_blend_sha256':r['applied_blend_sha256'],'source_contact_sha256':sha(source/'contact-review.json'),'cage_sha256':sha(cage),'old_hair_roles':sorted(old),'new_hair_node':name,'canonical_material':d['role'],'editable_blend_sha256':sha(out/'editable-cage.blend'),'applied_blend_sha256':sha(out/'applied-study.blend'),'study_glb_sha256':sha(out/'candidate.glb'),'contact_verified':False,'visual_accepted':False,'signed_runtime':False},indent=2)+'\n')
