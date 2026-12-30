"""Build a single coherent artist-editable side/back hair shell from an
explicit control cage, not a chain of procedural tapered hair tubes.

This is an unaccepted technical art workspace. Original B05 head/face/rig,
apparel, existing fringe/cap and material are protected. Contact and visual
review are separate mandatory gates. No Project signing or asset replacement.
"""
import bpy,sys,json,math,hashlib,bmesh
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,cage,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
receipt=json.loads((source/'support-fit-receipt.json').read_text());definition=json.loads(cage.read_text())
need(receipt['candidate_glb_sha256']==sha(source/'candidate.glb')==definition['source_glb_sha256'] and
     receipt['candidate_blend_sha256']==sha(source/'candidate.blend'),'Exact original support-fitted B05 source required')
need(definition['version']==1 and definition['kind']=='artist_editable_long_wrap_study' and definition['role']=='Fate_Hair_Base',
     'Explicit artist side/back cage required')
rows=definition['rows'];thickness=definition['thickness_m'];nr=len(rows);nc=len(rows[0])
need(5<=nr<=32 and 6<=nc<=64 and len(thickness)==nr and all(.001<=x<=.015 for x in thickness) and
     all(len(row)==nc and all(len(p)==3 and all(math.isfinite(x) for x in p) for p in row) for row in rows),'Invalid quad cage')
need(all(.04<=math.hypot(x,y)<=.27 and 1.2<=z<=1.70 for row in rows for x,y,z in row),'Cage outside original head/shoulder envelope')
need(all(rows[i][j][2]>rows[i+1][j][2] for i in range(nr-1) for j in range(nc)), 'Cage rows must progress crown to hem')
relief=definition.get('outer_surface_thickness_m',[[value]*nc for value in thickness])
need(len(relief)==nr and all(len(row)==nc and all(math.isfinite(x) and .001<=x<=.018 for x in row)for row in relief),
     'Explicit artist outer clump surface relief invalid')
islands=definition.get('clump_uv_islands',[]);seams=definition.get('artist_clump_boundary_columns',[])
if islands:
    need(islands[0]['columns'][0]==0 and islands[-1]['columns'][1]==nc-1 and
         all(x['columns'][0]<x['columns'][1] and all(type(y)is int and 0<=y<nc for y in x['columns']) and
             all(len(x[k])==2 and 0<=x[k][0]<x[k][1]<=1 for k in ('u','v'))for x in islands) and
         all(a['columns'][1]==b['columns'][0]for a,b in zip(islands,islands[1:])) and
         seams==[islands[0]['columns'][0]]+[x['columns'][1]for x in islands], 'Explicit contiguous artist clump UV islands invalid')

out=out.resolve();need(not out.exists() and out.parent.is_dir() and not out.is_relative_to(source.resolve()),'Choose fresh study directory');out.mkdir()
bpy.ops.wm.open_mainfile(filepath=str(source/'candidate.blend'),use_scripts=False)
rig=bpy.data.objects['Fate_HeadRig_v01'];cap=bpy.data.objects['Fate_Hair_Cap_Original'];mat=bpy.data.materials[definition['role']]
old={f'Fate_BackLock_{i:02}'for i in range(11)}|{f'Fate_SideLock_{s}_{i}'for s in (-1,1)for i in range(2)}
need(all(bpy.data.objects.get(n) and bpy.data.objects[n].type=='MESH' for n in old),'Original side/back role inventory changed')
def geom(o):
    ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles()
    v=[ev.matrix_world@x.co for x in m.vertices];t=[tuple(q.vertices) for q in m.loop_triangles];ev.to_mesh_clear()
    return v,t,BVHTree.FromPolygons(v,t,all_triangles=True)
cap_tree=geom(cap)[2];v=[];uv=[];faces=[];n=nr*nc
for layer in (0,1):
    for r,row in enumerate(rows):
        for c,p in enumerate(row):
            q=Vector(p);radial=Vector((q.x,q.y,0)).normalized()
            if r==0:
                # Explicit root attachment to the actual original cap along
                # the artist-authored cage's ray; no old topology indexes.
                origin=Vector((0,0,q.z))+radial*.30
                loc,normal,idx,d=cap_tree.ray_cast(origin,-radial,.30)
                need(loc is not None,'Artist root ray misses actual cap at column '+str(c))
                q=loc-radial*.0008
            v.append(tuple(q+radial*relief[r][c]*layer));uv.append((c/(nc-1),r/(nr-1)))
for layer in (0,1):
    for r in range(nr-1):
        for c in range(nc-1):
            k=layer*n+r*nc+c;faces.append((k,k+1,k+nc+1,k+nc))
boundary=list(range(nc))+[i*nc+nc-1 for i in range(1,nr)]+[n-1-i for i in range(1,nc)]+[i*nc for i in range(nr-2,0,-1)]
for a,b in zip(boundary,boundary[1:]+boundary[:1]):faces.append((a,b,b+n,a+n))
# Save hair-only retired role inventory, not a claim that old artwork was
# already approved. Original inputs stay byte unchanged.
for name in sorted(old):bpy.data.objects.remove(bpy.data.objects[name],do_unlink=True)
name='Fate_Hair_BackSideShell_Study';mesh=bpy.data.meshes.new(name);mesh.from_pydata(v,[],faces);mesh.update()
bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(mesh);bm.free();mesh.update()
o=bpy.data.objects.new(name,mesh);bpy.context.scene.collection.objects.link(o);o.parent=rig;mesh.materials.append(mat)
for p in mesh.polygons:p.use_smooth=True
# Stable artist cage coordinates stay separate from the paint UV seams;
# Blender subdivision interpolates them for later clearance/topology review.
cu=mesh.attributes.new('ART_CageU','FLOAT','POINT');cv=mesh.attributes.new('ART_CageV','FLOAT','POINT')
for i,(u,vv)in enumerate(uv):cu.data[i].value=u;cv.data[i].value=vv
lay=mesh.uv_layers.new(name='Fate_Hair_Wrap_UV0')
# Artist-approved lock islands are polygon-local: adjacent locks retain
# joined geometry while their painted band direction and phase are
# independently editable in the UV editor. No procedural image noise.
for poly in mesh.polygons:
    cols=[(mesh.loops[i].vertex_index%n)%nc for i in poly.loop_indices]
    column=sum(cols)/len(cols)
    island=next((x for x in islands if x['columns'][0]<=column<=x['columns'][1]),None)
    for i in poly.loop_indices:
        u,vv=uv[mesh.loops[i].vertex_index]
        if island:
            left,right=island['columns'];local=min(1.,max(0.,(u*(nc-1)-left)/(right-left)))
            u=island['u'][0]+local*(island['u'][1]-island['u'][0])
            vv=island['v'][0]+vv*(island['v'][1]-island['v'][0])
        lay.data[i].uv=(u,vv)
if seams:
    seam_group=o.vertex_groups.new(name='ART_HairClumpBoundary')
    seam_group.add([i for i in range(len(v))if (i%n)%nc in seams],1,'REPLACE')
    tip_group=o.vertex_groups.new(name='ART_HairClumpHem')
    tip_group.add([i for i in range(len(v))if (i%n)//nc==nr-1],1,'REPLACE')

# Explicit artist weight envelope: scalp rows remain exactly Head-bound;
# long hems may follow the existing neck/chest support. This is standard
# editable skinning, not a secondary hair solver or hidden movement.
weights=definition.get('skin_weights_by_row',[{'Fate_Head':1.}for _ in rows])
need(len(weights)==nr and weights[0]=={'Fate_Head':1.},'Root row must remain fully head-bound')
for r,m in enumerate(weights):
    need(isinstance(m,dict) and 1<=len(m)<=4 and all(k in {'Fate_Head','Fate_Neck','Fate_Chest'} and k in rig.data.bones and
        type(w) in (int,float) and math.isfinite(w) and 0<w<=1 for k,w in m.items()) and abs(sum(m.values())-1.)<1e-6,
        'Invalid explicit artist bone weights at cage row '+str(r))
    ids=[layer*n+r*nc+c for layer in (0,1)for c in range(nc)]
    for bone,weight in m.items():
        g=o.vertex_groups.get(bone)or o.vertex_groups.new(name=bone);g.add(ids,weight,'REPLACE')
root=o.vertex_groups.new(name='ART_HairRoot_Inner');root.add(list(range(nc)),1,'REPLACE')
# Retain actual editable low-poly control mesh with a standard Blender
# subdivision preview. Crease only root attachment boundary so the artist
# can sculpt the complete long silhouette without sliding the cap anchor.
crease=mesh.attributes.new('crease_edge','FLOAT','EDGE')
root_vertices=set(range(nc))|set(range(n,n+nc))
for e in mesh.edges:
    if set(e.vertices)<=root_vertices:crease.data[e.index].value=1.
    elif all((i%n) in boundary for i in e.vertices):crease.data[e.index].value=.25
    elif seams and all(i>=n for i in e.vertices) and (e.vertices[0]%n)%nc==(e.vertices[1]%n)%nc and (e.vertices[0]%n)%nc in seams:
        e.use_seam=True;crease.data[e.index].value=.30

sub=o.modifiers.new('Artist surface subdivision','SUBSURF');sub.levels=2;sub.render_levels=2
skin=o.modifiers.new('Existing original head rigid mount','ARMATURE');skin.object=rig
o['FateArtTopology']='One connected editable quad side/back curtain, original HairBase role'
o['FateArtRoot']='Explicit cap anchor strip';o['FateArtRowWeights']=json.dumps(weights);o['FateArtStudy']='NOT ACCEPTED; contact and visual review required'
o['FateArtReplacedHairRoles']=json.dumps(sorted(old))
bpy.ops.wm.save_as_mainfile(filepath=str(out/'editable-cage.blend'))
# Export a separate applied-geometry study for the existing native runtime.
# Apply subdivision ONLY on the added hair cage: other original meshes and
# shape keys retain their original modifier/export semantics.
bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
bpy.ops.object.modifier_apply(modifier=sub.name)
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'applied-study.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'candidate.glb'),export_format='GLB',export_skins=True,
    export_morph=True,export_morph_normal=False,export_animations=False)
need(sha(source/'candidate.glb')==definition['source_glb_sha256'] and sha(source/'candidate.blend')==receipt['candidate_blend_sha256'],
     'Original source changed during study')
(out/'study-receipt.json').write_text(json.dumps({'version':1,'kind':'unsigned_unaccepted_artist_wrap_shell_study',
    'source_glb_sha256':receipt['candidate_glb_sha256'],'source_blend_sha256':receipt['candidate_blend_sha256'],
    'cage_sha256':sha(cage),'artist_clump_uv_islands':islands,'artist_skin_weights_by_row':weights,'old_hair_roles':sorted(old),'new_hair_node':name,'canonical_material':definition['role'],
    'editable_blend_sha256':sha(out/'editable-cage.blend'),'applied_blend_sha256':sha(out/'applied-study.blend'),
    'study_glb_sha256':sha(out/'candidate.glb'),'contact_verified':False,'visual_accepted':False,'signed_runtime':False},indent=2)+'\n')
