"""Source-only original-v3 artist-sewn head/neck/upper-body joint study.
Preserve actual source face above explicit cut and existing body below
its original upper ring. Replace obsolete overlapping caps/sleeve with
explicit artist-authored local bridge contours, one continuous DCC skin.
Named semantic duplicates share exact positions/skin/morph/normal rows.
No native binding or signed physical body/collision transfer.
"""
import bpy,sys,json,hashlib,math,collections,struct
from pathlib import Path
from mathutils import Vector,Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB,report
source,cage,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
d=json.loads(cage.read_text());g=GLB(source.read_bytes())
need(d['schema']==1 and d['kind']=='original_v3_artist_sewn_anatomical_source'and d['source_glb_sha256']==sha(source)and report(source.read_bytes())['checks_pass'] and g.doc['extensions']['FATE_npr_expression']['version']==3,'Exact original v3 source and explicit artist seam definition required')
need(not out.exists()and out.parent.is_dir()and not out.resolve().is_relative_to(source.resolve().parent),'Choose separate source-only output')
head_name='Fate_Head_Base_v01';neck_name='Fate_Neck_Interface_v01';body_name='Fate_BaseBody_v01';ns={n['name']:n for n in g.doc['nodes']};palette=[g.doc['nodes'][i]['name']for i in g.doc['skins'][0]['joints']]
role_names={'head':head_name,'neck':neck_name,'body':body_name};role_material={'head':'Fate_Head_Skin','neck':'Fate_Neck_Skin','body':'Fate_BaseBody_Neutral'}
def ac(i):
    a=g.doc['accessors'][i];_,_,r=g.accessor(i,a['type'],[a['componentType']],morph='sparse'in a);return list(r)
def xyz(v):return Vector((v[0],-v[2],v[1]))
def read(role):
    n=ns[role_names[role]];need(n['skin']==0 and not any(k in n for k in ('translation','rotation','matrix','scale')),'Original source node transform/skin changed');m=g.doc['meshes'][n['mesh']];need(len(m['primitives'])==1,'Expected single source primitive');p=m['primitives'][0];need(g.doc['materials'][p['material']]['name']==role_material[role],'Original named skin role changed');a=p['attributes'];vr=ac(a['POSITION']);pos=[xyz(v)for v in vr];normal=[xyz(v)for v in ac(a['NORMAL'])];uv=[(u,1.-v)for u,v in ac(a['TEXCOORD_0'])];weights=[{palette[j]:float(w)for j,w in zip(js,ws)if w>0}for js,ws in zip(ac(a['JOINTS_0']),ac(a['WEIGHTS_0']))];keys=m.get('extras',{}).get('targetNames',[]);morph={k:[xyz(v)for v in ac(q['POSITION'])]for k,q in zip(keys,p.get('targets',[]),strict=True)};indices=[q[0]for q in ac(p['indices'])];tris=[tuple(indices[i:i+3])for i in range(0,len(indices),3)];return {'raw_pos':vr,'pos':pos,'normal':normal,'uv':uv,'weights':weights,'morph':morph,'tris':tris,'primitive':p}
old={k:read(k)for k in role_names};keys=list(old['head']['morph'])+list(old['body']['morph']);need(len(keys)==len(set(keys)) and 'FATE_EXP_Smile'in keys,'Exact original static/body/smile targets required')
need(not old['neck']['morph'],'Old source sleeve unexpectedly authored morphs')
# Weld old source UV-split body only where exact source XYZ, original skin
# and all actual morph rows are identical. Per-loop UV/normals retained.
vertices=[];weights=[];mdeltas=[];prov=[];faces=[];maps={};retained={};removed={}
def new_vert(v,w,md,pr):
    i=len(vertices);vertices.append(Vector(v));weights.append(w);mdeltas.append({k:Vector(md.get(k,(0,0,0)))for k in keys});prov.append(pr);return i
for role in ('head','body'):
    q=old[role];keep=[];cut=d['head_cut_height_m']if role=='head'else d['body_open_cap_height_m'];eps=1e-6
    for tri in q['tris']:
        z=[q['pos'][i].z for i in tri];keep.append(all(v>=cut-eps for v in z)if role=='head'else all(v<=cut+eps for v in z))
    removed[role]=[i for i,k in enumerate(keep)if not k];retained[role]=[i for i,k in enumerate(keep)if k];used={idx for i in retained[role]for idx in q['tris'][i]};mp=[None]*len(q['pos']);canonical={}
    for i in sorted(used):
        # Only the original Body UV seam has repeated raw positions; no
        # unrelated old mesh roles ever share a canonical weld vertex.
        key=q['raw_pos'][i];md={k:v[i]for k,v in q['morph'].items()}
        if key in canonical:
            j=canonical[key];need(weights[j]==q['weights'][i]and all(tuple(mdeltas[j][k])==tuple(md.get(k,Vector()))for k in keys),'Conflicting original exact source UV duplicate skin/morph');mp[i]=j;prov[j]['source_vertices'].append(i)
        else:
            j=new_vert(q['pos'][i],q['weights'][i],md,{'role':role,'source_vertices':[i]});mp[i]=j;canonical[key]=j
    maps[role]=mp
    for i in retained[role]:
        tri=q['tris'][i];faces.append({'role':role,'ids':tuple(mp[x]for x in tri),'uv':[q['uv'][x]for x in tri],'normal':[q['normal'][x]for x in tri],'source_triangle':i})

# Source boundary topology must identify exact artist-approved source cut
# loop, not assume old vertex IDs or approximate nearest vertex welding.
def edge_inventory(fs):
    e=collections.defaultdict(list)
    for face in fs:
        t=face['ids']
        for a,b in zip(t,t[1:]+t[:1]):e[tuple(sorted((a,b)))].append((a,b))
    return e
def boundary_loops(edges):
    adj=collections.defaultdict(set)
    for (a,b),rows in edges.items():
        if len(rows)==1:adj[a].add(b);adj[b].add(a)
    need(all(len(s)==2 for s in adj.values()),'Source boundary is not simple closed loops');seen=set();rings=[]
    for start in sorted(adj):
        if start in seen:continue
        row=[start];seen.add(start);prev=None;cur=start
        while True:
            nxt=next(x for x in sorted(adj[cur])if x!=prev)
            if nxt==start:break
            need(nxt not in seen,'Boundary loop repeated vertex');seen.add(nxt);row.append(nxt);prev,cur=cur,nxt
        rings.append(row)
    return rings
def order_ring(role,z,count):
    fs=[f for f in faces if f['role']==role];edges=edge_inventory(fs);rings=boundary_loops(edges);chosen=[r for r in rings if len(r)==count and all(abs(vertices[i].z-z)<1e-6 for i in r)];need(len(chosen)==1,'Exact single artist-selected source boundary ring missing: '+role);r=chosen[0];start=min(r,key=lambda i:(vertices[i].y,abs(vertices[i].x),i));i=r.index(start);r=r[i:]+r[:i]
    if vertices[r[1]].x<vertices[r[-1]].x:r=[r[0]]+list(reversed(r[1:]))
    need(vertices[r[1]].x>vertices[r[-1]].x,'Ambiguous positive source contour direction');return r,edges,rings
hr,he,hl=order_ring('head',d['head_cut_height_m'],d['expected_head_boundary_vertices']);br,be,bl=order_ring('body',d['body_open_cap_height_m'],d['expected_body_boundary_vertices']);need(sorted(map(len,hl))==[26,26,64]and sorted(map(len,bl))==[48],'Original source eye/cap boundary topology not expected');need(len(hr)==64 and len(br)==48,'Explicit source bridge 64→48 only')
need(all(weights[i]=={'Fate_Head':1.}for i in hr) and all(weights[i]=={'Fate_Neck':1.}for i in br),'Exact original head/body seam weight owners differ')
# Standard local closed artist control curve between actual source surfaces.
# Only new under-chin/neck bridge vertices are interpolated from manually
# authored 16 control landmarks, never a generated head or body.
def catmull(points,i,n):
    t=i*len(points)/n;k=int(t);u=t-k;a,b,c,d=[Vector(points[(k+j)%len(points)])for j in (-1,0,1,2)]
    return .5*((2*b)+(-a+c)*u+(2*a-5*b+4*c-d)*u*u+(-a+3*b-3*c+d)*u*u*u)
def seam_delta(r,f,k):
    t=f*len(r);i=int(t);u=t-i;return mdeltas[r[i%len(r)]][k].lerp(mdeltas[r[(i+1)%len(r)]][k],u)
rings=[hr];names=['HeadSourceCut'];need([q['name']for q in d['artist_loops']]==['JawShoulder','ChinNeckTurn','UpperNeckSupport'],'Exact explicit artist bridge role sequence required')
for spec in d['artist_loops']:
    n=spec['count'];p=spec['landmarks'];hw=spec['head_weight'];hm=spec['head_morph_weight'];bm=spec['body_morph_weight'];need(n in (48,64) and len(p)==16 and all(len(q)==3 and all(math.isfinite(x)for x in q)and abs(q[0])<=.06 and -.08<=q[1]<=.07 and 1.425<q[2]<1.452 for q in p)and all(0<x<1 for x in (hw,hm)) and 0<=bm<=1,'Invalid artist bridge controls')
    row=[]
    for i in range(n):
        f=i/n;pos=catmull(p,i,n);md={k:seam_delta(hr,f,k)*hm+seam_delta(br,f,k)*bm for k in keys};row.append(new_vert(pos,{'Fate_Head':hw,'Fate_Neck':1.-hw},md,{'role':'artist_bridge','loop':spec['name'],'ordinal':i,'source_head_boundary_fraction':f,'source_body_boundary_fraction':f,'head_morph_weight':hm,'body_morph_weight':bm}))
    rings.append(row);names.append(spec['name'])
rings.append(br);names.append('BodySourceOpenCap');need(all(max(vertices[i].z for i in y)<min(vertices[i].z for i in x) for x,y in zip(rings,rings[1:])), 'Artist loops must progress without vertical order reversal')
# Explicit zipper transition with rings aligned by actual source contour
# front anchor. Equal-ring spans are quads split into triangles; 64→48
# distributes each 4:3 sector deterministically and retains all boundaries.
uv={i:(j/len(row),k/(len(rings)-1))for k,row in enumerate(rings)for j,i in enumerate(row)};bridge=[]
def add_tri(t,role):
    u=[uv[i][0]for i in t];wrap=max(u)-min(u)>.5;bridge.append({'role':role,'ids':tuple(t),'uv':[(a+(1 if wrap and a<.5 else 0),uv[i][1])for i,a in zip(t,u)],'normal':None,'source_triangle':None})
for k,(a,b)in enumerate(zip(rings,rings[1:])):
    role='head'if k<2 else'neck';i=j=0;n,m=len(a),len(b)
    while i<n or j<m:
        ai,bi=a[i%n],b[j%m];si=(i+1)*m if i<n else 10**9;sj=(j+1)*n if j<m else 10**9
        if si==sj:add_tri((ai,a[(i+1)%n],bi),role);add_tri((a[(i+1)%n],b[(j+1)%m],bi),role);i+=1;j+=1
        elif si<sj:add_tri((ai,a[(i+1)%n],bi),role);i+=1
        else:add_tri((ai,b[(j+1)%m],bi),role);j+=1
# Match exact original directed boundary orientation (no guessed winding).
e=edge_inventory(bridge);key=tuple(sorted((hr[0],hr[1])));need(len(e[key])==1 and len(he[key])==1,'Actual upper sewn boundary edge missing')
if e[key][0]==he[key][0]:
    for f in bridge:f['ids']=tuple(reversed(f['ids']));f['uv'].reverse()
faces.extend(bridge);edges=edge_inventory(faces);need(all(len(v)<=2 and (len(v)==1 or v[0]==tuple(reversed(v[1])))for v in edges.values()),'Continuous sewn source edge manifold or winding failure');loops=boundary_loops(edges);need(sorted(map(len,loops))==[26,26],'Only original eye aperture boundaries may remain open')
adj=collections.defaultdict(set)
for a,b in edges:adj[a].add(b);adj[b].add(a)
seen=set();stack=[0]
while stack:
    q=stack.pop()
    if q in seen:continue
    seen.add(q);stack.extend(adj[q]-seen)
need(len(seen)==len(vertices),'Continuous source artist sewn skin is not one connected component')
need(all((vertices[b]-vertices[a]).cross(vertices[c]-vertices[a]).length>1e-10 for f in faces for a,b,c in [f['ids']]),'Degenerate actual sewn source triangles')

# Actual Blender original imported rig and other face/expression assets.
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source),merge_vertices=False);rig=bpy.data.objects['Fate_HeadRig_v01'];need(rig.type=='ARMATURE','Original Blender rig missing')
source_collection=bpy.data.collections.new('ART_OriginalSource_ClosedBody_NotNativeBound');bpy.context.scene.collection.children.link(source_collection)
for role,name in role_names.items():
    o=bpy.data.objects[name];o.name='SOURCE_'+name;source_collection.objects.link(o)
    for c in list(o.users_collection):
        if c!=source_collection:c.objects.unlink(o)
    o.hide_render=True;o.hide_set(True);o['FateSourceOnly']='Original untouched reference; no native seam or physical binding'
# The continuous global normal is shared across every semantic seam.
continuous_collection=bpy.data.collections.new('ART_ContinuousSewnAnatomy');bpy.context.scene.collection.children.link(continuous_collection);semantic_collection=bpy.data.collections.new('ART_NamedSemanticPieces_NotNativeBound');bpy.context.scene.collection.children.link(semantic_collection)
materials={k:bpy.data.materials[role_material[k]]for k in role_names};shared_normal_ids=set(hr)|set(br)|{i for row in rings[1:-1]for i in row}

def make_mesh(name,fs,collection,hide=False,global_normals=None):
    ids=sorted({i for f in fs for i in f['ids']});local={i:j for j,i in enumerate(ids)};ms=bpy.data.meshes.new(name);ms.from_pydata([vertices[i]for i in ids],[],[tuple(local[i]for i in f['ids'])for f in fs]);ms.update();o=bpy.data.objects.new(name,ms);collection.objects.link(o);o.parent=rig;o.matrix_world=Matrix.Identity(4);roles=list(dict.fromkeys(f['role']for f in fs))
    for k in roles:ms.materials.append(materials[k])
    lay=ms.uv_layers.new(name='UVMap');att=ms.attributes.new('ART_SewnGlobalVertex','INT','POINT')
    for i,gid in enumerate(ids):att.data[i].value=gid
    for poly,f in zip(ms.polygons,fs,strict=True):
        poly.use_smooth=True;poly.material_index=roles.index(f['role']);need(tuple(ids[i]for i in poly.vertices)==f['ids'],'Actual Blender mesh face order changed')
        for loop,uv in zip(poly.loop_indices,f['uv'],strict=True):lay.data[loop].uv=uv
    ms.update()
    if global_normals is None:global_normals={gid:ms.vertices[i].normal.copy()for i,gid in enumerate(ids)}
    custom=[]
    for poly,f in zip(ms.polygons,fs,strict=True):
        for j,gid in enumerate(f['ids']):custom.append(global_normals[gid] if gid in shared_normal_ids or f['normal']is None else f['normal'][j])
    ms.normals_split_custom_set(custom)
    for bone in sorted({k for gid in ids for k in weights[gid]}):
        gr=o.vertex_groups.new(name=bone)
        for i,gid in enumerate(ids):
            w=weights[gid].get(bone,0.);need(abs(sum(weights[gid].values())-1.)<1e-5,'Invalid original/new sewn skin weights')
            if w:gr.add([i],w,'REPLACE')
    o.shape_key_add(name='Basis')
    for k in keys:
        if not any(mdeltas[gid][k].length>1e-9 for gid in ids):continue
        key=o.shape_key_add(name=k)
        for i,gid in enumerate(ids):key.data[i].co=vertices[gid]+mdeltas[gid][k]
    mod=o.modifiers.new('Exact original rig','ARMATURE');mod.object=rig;o.hide_render=hide;o.hide_set(hide);o['FateArtStudy']='Unsigned original continuous seam source only, no native binding/physical transfer';return o,ids,local,global_normals
continuous,ci,cl,normals=make_mesh('Fate_ArtistContinuous_HeadNeckBody_Study',faces,continuous_collection);need(ci==list(range(len(vertices))),'Actual continuous vertex owner coverage mismatch');pieces={}
for role,name in role_names.items():
    f=[x for x in faces if x['role']==role];o,ids,local,_=make_mesh(name,f,semantic_collection,True,normals);pieces[role]={'node':name,'global_vertex_ids':ids,'local':local,'triangle_count':len(f),'shape_keys':[k.name for k in o.data.shape_keys.key_blocks][1:]}
# Exact semantic seam rows explicit, no old mesh numeric offset transfer.
def seam(name,row,roles):
    out=[]
    for i in row:
        need(all(i in pieces[r]['local']for r in roles),'Canonical semantic duplicate missing')
        out.append({'continuous_vertex':i,'semantic_vertices':{r:pieces[r]['local'][i]for r in roles},'position':list(vertices[i]),'normal':list(normals[i]),'weights':weights[i],'morph_deltas':{k:list(v)for k,v in mdeltas[i].items()},'provenance':prov[i]})
    return {'name':name,'roles':roles,'vertices':out}
seams=[seam('head_neck',rings[2],['head','neck']),seam('neck_body',br,['neck','body'])]
# No dynamic new neck target may be silently inferred: old genuine smile
# is zero at this cut; if not, a new explicit runtime binding is needed.
need(all(mdeltas[i]['FATE_EXP_Smile'].length<1e-8 for i in pieces['neck']['global_vertex_ids']),'New neck smile rows require explicit new authored expression binding, not copied v3')
# The original closed body is retained as an explicitly separate source
# reference. Current cooker couples rendered Body slot/skirt; no carryover.
body_digest=hashlib.sha256(json.dumps({'primitive':old['body']['primitive'],'positions':old['body']['raw_pos'],'indices':old['body']['tris']},separators=(',',':')).encode()).hexdigest()
need(sha(source)==d['source_glb_sha256'],'Original source altered');out.mkdir();bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(out/'artist-sewn-continuous.blend'))
(out/'physical-contact-source.json').write_text(json.dumps({'schema':1,'kind':'separate_original_closed_physical_body_reference_not_bound','source_glb_sha256':sha(source),'source_body_node':body_name,'actual_source_body_geometry_sha256':body_digest,'closed_original_body_reference_object':'SOURCE_'+body_name,'rendered_body_semantic_piece':body_name,'old_source_raw_vertex_to_render_continuous':maps['body'],'closed_original_source_triangles':len(old['body']['tris']),'rendered_open_body_triangles':len(retained['body']),'requires_explicit_new_native_physical_review':True,'signed_runtime':False,'no_numeric_garment_index_transfer':True},indent=2)+'\n')
(out/'sewn-study-receipt.json').write_text(json.dumps({'schema':1,'kind':'unsigned_artist_sewn_original_v3_source_study','source_glb_sha256':sha(source),'artist_cage_sha256':sha(cage),'editable_blender_sha256':sha(out/'artist-sewn-continuous.blend'),'continuous_node':continuous.name,'vertices':len(vertices),'triangles':len(faces),'bridge_triangles':len(bridge),'actual_boundary_loops':[len(r)for r in loops],'source_role_names':role_names,'source_retained_triangles':retained,'source_removed_cap_triangles':removed,'source_raw_vertex_to_continuous':maps,'source_provenance':prov,'semantic_pieces':pieces,'explicit_seams':seams,'original_expression_mapping':g.doc['extensions']['FATE_npr_expression'],'physical_contact_reference_sha256':sha(out/'physical-contact-source.json'),'independent_pose_gate':False,'signed_runtime':False,'native_bound':False,'visual_accepted':False},indent=2)+'\n')
print('Actual artist continuous source sewn:',len(vertices),'vertices',len(faces),'triangles, two eye openings only; semantic boundary exact receipt; independent actual pose/contact review required')
