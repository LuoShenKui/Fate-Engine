"""Exact standard Base V0: editable zero-delta artist handoff, not a sculpt.
Trusted local canonical immutable input files only; no stage, rig or art approval.
"""
import bpy,sys,json,math,hashlib,collections,importlib.util
from pathlib import Path
import numpy as np
BASE='ed8691a698ff36013a35dcd01ef8a6174b587f7129de3f5cc92d5c99207b97c7'
BASE_RECEIPT='5dc7d33f274278c37bd8407deb7bd6db31c37990d6c8a2767059f83f5d1a7523'
UTILITY='b0ea7c76943d5633a7be57183e9bd215ffe18581c54de6fd2281afa8aea8b902'
NASAL='b3ad6ec875e61d32e2038f52b86d4491ff18a1c0e0efa3d8ea6951e83df3e1db'
ORBIT='2c9122fad366c080b3aeda9b2ab5a79c7044f0a8a9df1f38ab44ff7e73406a63'
FILE='Fate-CC0-Standard-Base-v0-Artist-Handoff-DRAFT.blend'
REGIONS={'ART_Orbital_Lid':'ART_GUIDE_Orbital_Lid','ART_Jaw_Cheek':'ART_GUIDE_Jaw_Cheek','ART_Nose_Lip_Profile':'ART_GUIDE_Nose_Lip_Profile'}
def need(x,m):
    if not x:raise ValueError(m)
def sha(p):
    with p.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def pin(p,h):
    need(p.is_file()and p.resolve(strict=True)==p and sha(p)==h,'Exact canonical input required');return p
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def write(p,value):
    with p.open('x',encoding='utf8')as f:json.dump(value,f,sort_keys=True,indent=2,allow_nan=False);f.write('\n')
def fresh(p):
    need(not p.exists()and not p.is_symlink()and p.parent.resolve(strict=True)==p.parent,'Fresh private output directory only');p.mkdir(mode=0o700)
def utility(p):
    pin(p,UTILITY);spec=importlib.util.spec_from_file_location('standard_base',p);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);return m

def checked_open(A,p):
    # Inspect only datablock names before loading. No images are appended;
    # refuse every saved image except the recognized empty Render Result.
    A.canonical(p)
    with bpy.data.libraries.load(str(p),link=False)as (src,dst):
        need(set(src.images)<={'Render Result'},'Unexpected saved image datablock; no private/external image loading')
    need(bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False)=={'FINISHED'},'Actual source open did not finish')
    s=bpy.context.scene
    need(Path(bpy.data.filepath).resolve()==p and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,'Exact fresh no-autoexec source only')
    for im in bpy.data.images:
        need(im.name=='Render Result' and im.type=='RENDER_RESULT' and im.source=='VIEWER' and not im.filepath and not im.packed_file and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),'Only recognized empty builtin Render Result allowed; no image payload/dependency')
    need(not bpy.data.libraries and not bpy.data.texts,'Unexpected external/reference content')
    need({o.name for o in s.objects if o.type=='MESH'}==set(A.NAMES) and all(o.type in ('MESH','CAMERA')for o in s.objects)and len(bpy.data.scenes)==1 and set(bpy.data.objects)==set(s.objects) and set(bpy.data.meshes)=={o.data for o in s.objects if o.type=='MESH'}and set(bpy.data.cameras)=={o.data for o in s.objects if o.type=='CAMERA'}and not bpy.data.actions and not bpy.data.armatures and not bpy.data.curves and not bpy.data.lights and not bpy.data.materials and not bpy.data.node_groups,'Exact global selected adult anatomy and review camera inventory only')
    bpy.context.view_layer.update();return s

def inputs(A,base,rp,npth,opth):
    for p,h in ((base,BASE),(rp,BASE_RECEIPT),(npth,NASAL),(opth,ORBIT)):pin(p,h)
    r=json.loads(rp.read_text());n=json.loads(npth.read_text());o=json.loads(opth.read_text())
    need(r['candidate_blend_sha256']==BASE and r['provenance']==A.LIC and not r['stageable'] and not r['artist_accepted']and not r['native_accepted'] and n['source_topology_sha256']==o['source_topology_sha256']==A.NAMES[A.BODY][1],'Exact neutral source/selections')
    return r,n,o

def graph(mesh):
    f=[tuple(p.vertices)for p in mesh.polygons];adj=[set()for _ in mesh.vertices];edges=collections.Counter()
    for q in f:
        for i,j in zip(q,q[1:]+q[:1]):adj[i].add(j);adj[j].add(i);edges[tuple(sorted((i,j)))]+=1
    need(all(v==2 for v in edges.values()),'Closed source topology required');return adj
def path(row,adj,closed=False):
    need(len(row)==len(set(row))and all(isinstance(i,int)and 0<=i<len(adj)for i in row)and all(j in adj[i]for i,j in zip(row,row[1:])) and (not closed or row[-1] in adj[row[0]]),'Actual selected path changed')
def cut(row,adj,inside):
    path(row,adj,True);U=set(range(len(adj)))-set(row);parts=[]
    while U:
        i=U.pop();q={i};Q=[i]
        while Q:
            for j in adj[Q.pop()]&U:U.remove(j);q.add(j);Q.append(j)
        parts.append(q)
    need(sorted(map(len,parts))==[inside,len(adj)-inside-len(row)],'Actual selected region cut mismatch');return min(parts,key=len)|set(row)
def expand(q,adj,n):
    q=set(q)
    for _ in range(n):q|={j for i in q for j in adj[i]}
    return q

def masks(body,n,o):
    a=graph(body.data);orbital=set();jaw=set()
    for d in o['sides'].values():
        need(len(d['outer'])==24 and len(d['rim'])==24 and len(d['inner'])==20,'Actual ocular source paths required')
        for k in ('outer','rim','inner','broad'):path(d[k],a,True)
        outer=cut(d['outer'],a,288);need(set(d['rim'])|set(d['inner'])<=outer,'Actual eyelid/posterior paths must lie inside actual outer cut')
        orbital|=expand(outer,a,2)
    for k in ('L','R'):
        row=n['jaw'][k];need(len(row)==12,'Actual paired jaw source path required');path(row,a);jaw|=expand(row,a,4)
    chin=n['chin_profile']['ids'];path(chin,a);jaw|=expand(chin,a,2)
    nose=cut(n['nasal_boundary'],a,n['nasal_interior_count']);oral=cut(n['lip_skin_support'],a,n['lip_skin_support_interior_count'])
    nose_lip=expand(nose|oral,a,2)
    result={REGIONS['ART_Orbital_Lid']:orbital,REGIONS['ART_Jaw_Cheek']:jaw,REGIONS['ART_Nose_Lip_Profile']:nose_lip}
    # These are broad, overlapping artist selection aids; NOT automatic
    # displacement controls or independently validated exact anatomical masks.
    need(all(0<len(v)<len(a)for v in result.values()),'Invalid artist guide envelope');return result

def mesh_raw(o,A):
    m=o.data;return {'actual_raw_geometry_sha256':A.digest({'vertices':[list(v.co)for v in m.vertices],'faces':[list(p.vertices)for p in m.polygons]}),'vertices':len(m.vertices),'polygons':len(m.polygons),'matrix_world':[list(x)for x in o.matrix_world],'parent':o.parent.name if o.parent else None,'modifiers':[{'name':x.name,'type':x.type,'levels':x.levels,'render_levels':x.render_levels,'total_levels':x.total_levels,'show_viewport':x.show_viewport,'show_render':x.show_render}for x in o.modifiers],'uv_layers':[[u.name,A.digest([list(x.uv)for x in u.data])]for u in m.uv_layers]}
def verify_raw(A,s,r,body_controls):
    need(s.get('fate_cc0_standard_anatomy_base_candidate')and not s.get('fate_workspace_stageable')and not s.get('fate_art_accepted')and not s.get('fate_native_accepted') and not bpy.data.use_autopack,'Nonstageable actual source only')
    need(A.camera_state(s)==r['cameras'],'Exact existing neutral camera witness')
    for name,(up,dig,vc,fc)in A.NAMES.items():
        o=s.objects[name];m=o.data
        need(o.mode=='OBJECT'and not o.animation_data and not o.constraints and not m.animation_data and not m.materials and not o.get('fate_art_staged') and o.get('source_upstream_object')==up and o.get('source_license')=='CC0'and o.get('source_upstream_blend_sha256')==A.UP and o.get('fate_artist_draft_only'),'Exact unbound source provenance and mesh state required')
        got=mesh_raw(o,A);need(all(got[k]==r['mesh_state'][name][k]for k in got)and got['actual_raw_geometry_sha256']==dig and got['vertices']==vc and got['polygons']==fc,'Raw source/basis, topology, UV, eye or Multires state changed')
        if name!=A.BODY or not body_controls:need(not m.shape_keys and not o.vertex_groups,'Unexpected source key/group outside editable body')
    body=s.objects[A.BODY]
    need(set(bpy.data.shape_keys)==({body.data.shape_keys}if body_controls else set()),'Unexpected additional shape-key datablocks')
    return body

def evaluated_neutral(body,eyes):
    """Actual full saved Multires level3 neutral positions/connectivity only,
    not proof of edited geometry safety or raw sculpt displacement grid identity."""
    bpy.context.view_layer.update();dg=bpy.context.evaluated_depsgraph_get();out={}
    for o in (body,*eyes):
        e=o.evaluated_get(dg);m=e.to_mesh(preserve_all_data_layers=True,depsgraph=dg)
        try:
            h=hashlib.sha256();counts=[len(m.vertices),len(m.edges),len(m.polygons),len(m.loops)]
            h.update(np.asarray(counts,dtype='<u8').tobytes())
            for seq,prop,dtype,n in ((m.vertices,'co','<f4',counts[0]*3),(m.edges,'vertices','<i4',counts[1]*2),(m.polygons,'loop_start','<i4',counts[2]),(m.polygons,'loop_total','<i4',counts[2]),(m.loops,'vertex_index','<i4',counts[3])):
                a=np.empty(n,dtype=dtype);seq.foreach_get(prop,a);need(np.isfinite(a).all(),'Actual evaluated data nonfinite');h.update(a.tobytes())
            out[o.name]={'vertex_edge_polygon_loop_count':counts,'actual_evaluated_local_positions_connectivity_sha256':h.hexdigest()}
        finally:e.to_mesh_clear()
    return out

def read_groups(body,envelope,allow_subset=False):
    need(set(g.name for g in body.vertex_groups)==set(envelope),'Only explicit guide groups allowed')
    group_names={g.index:g.name for g in body.vertex_groups};actual={n:set()for n in envelope}
    for v in body.data.vertices:
        for g in v.groups:
            need(g.group in group_names and g.weight==1.,'Guide groups are binary selection masks, not skin weights')
            actual[group_names[g.group]].add(v.index)
    need(all(actual[n] and (actual[n]<=envelope[n]if allow_subset else actual[n]==envelope[n])for n in actual),'Guide mask exceeds verified initial envelope or is empty')
    return actual
def key_state(body,selected=None):
    K=body.data.shape_keys;need(K and K.use_relative and not K.animation_data and set(K.key_blocks.keys())=={'Basis',*REGIONS} and K.key_blocks[0].name=='Basis','Exact relative authoring keys required')
    basis=K.key_blocks['Basis'];P=[list(v.co)for v in body.data.vertices];need([list(v.co)for v in basis.data]==P,'Actual raw neutral Basis changed')
    rows={}
    for name in REGIONS:
        k=K.key_blocks[name];need(k.relative_key==basis and not k.vertex_group and not k.mute and k.slider_min==0 and k.slider_max==1 and k.value==(1 if name==selected else 0)and len(k.data)==len(P),'Exact explicit selected key state, no hidden group modifier')
        delta=[]
        for i,v in enumerate(k.data):
            x=[float(v.co[j])-P[i][j]for j in range(3)]
            need(all(math.isfinite(y)for y in x),'Nonfinite authored endpoint')
            if any(y!=0 for y in x):delta.append([i,*x])
        need((name==selected and len(delta)>0)or(name!=selected and not delta),'No fake/nonisolated artist edit: only selected key may contain actual nonzero deltas')
        rows[name]=delta
    return rows
def scene_scope(s):
    need(s.get('fate_cc0_standard_artist_handoff_v1')and not s.get('fate_workspace_stageable')and not s.get('fate_base_morph_authored')and not s.get('fate_art_accepted')and not s.get('fate_native_accepted')and not bpy.data.use_autopack,'Exact private draft handoff markers')
def mask_witness(m):return {k:{'count':len(v),'index_digest':digest(sorted(v))}for k,v in m.items()}
def create(A,base,rp,npth,opth,out):
    r,n,o=inputs(A,base,rp,npth,opth);s=checked_open(A,base);need(A.snapshot(s)==r['mesh_state'],'Exact preexisting Base source audit');body=verify_raw(A,s,r,False);eyes=[s.objects[k]for k in A.NAMES if k!=A.BODY]
    neutral=evaluated_neutral(body,eyes);envelope=masks(body,n,o);fresh(out)
    for name,ids in envelope.items():body.vertex_groups.new(name=name).add(sorted(ids),1.,'REPLACE')
    basis=body.shape_key_add(name='Basis',from_mix=False)
    for name in REGIONS:
        key=body.shape_key_add(name=name,from_mix=False);key.relative_key=basis;key.value=0.
    key_state(body);read_groups(body,envelope);verify_raw(A,s,r,True);need(evaluated_neutral(body,eyes)==neutral,'Zero-key authoring changed actual evaluated neutral geometry')
    s['fate_cc0_standard_artist_handoff_v1']=True;s['fate_workspace_stageable']=False;s['fate_base_morph_authored']=False;s['fate_art_accepted']=False;s['fate_native_accepted']=False
    for obj in s.objects:obj.select_set(False)
    body.select_set(True);bpy.context.view_layer.objects.active=body;body.active_shape_key_index=1;body.vertex_groups.active_index=0
    scene_scope(s);f=out/FILE;bpy.context.preferences.filepaths.save_version=0;need(not bpy.data.use_autopack,'No Auto Pack before private handoff save')
    need(bpy.ops.wm.save_as_mainfile(filepath=str(f),compress=True)=={'FINISHED'},'Actual private handoff save failed');inputs(A,base,rp,npth,opth);verify_raw(A,s,r,True);key_state(body)
    write(out/'handoff-receipt.json',{'kind':'fate.standard_base.artist_handoff.v1','source_base_sha256':BASE,'source_base_receipt_sha256':BASE_RECEIPT,'nasal_selection_sha256':NASAL,'orbital_selection_sha256':ORBIT,'source_provenance':A.LIC,'handoff_blend_sha256':sha(f),'source_evaluated_neutral_level3':neutral,'guide_mask_witness':mask_witness(envelope),'explicit_guide_key_mapping':REGIONS,'all_three_keys_zero_delta':True,'no_actual_artist_edit':True,'no_rig_no_stage_no_art_acceptance':True})
    print('ACTUAL ZERO DELTA ARTIST HANDOFF SAVED')

def verify_handoff(A,base,rp,npth,opth,hand,hr,hrsha):
    r,n,o=inputs(A,base,rp,npth,opth);pin(hr,hrsha);q=json.loads(hr.read_text());pin(hand,q['handoff_blend_sha256'])
    need(q['kind']=='fate.standard_base.artist_handoff.v1'and q['source_base_sha256']==BASE and q['source_base_receipt_sha256']==BASE_RECEIPT and q['nasal_selection_sha256']==NASAL and q['orbital_selection_sha256']==ORBIT and q['source_provenance']==A.LIC and q['explicit_guide_key_mapping']==REGIONS and q['all_three_keys_zero_delta']and q['no_actual_artist_edit'] and q['no_rig_no_stage_no_art_acceptance'],'Exact prior handoff provenance')
    # Re-evaluate exact original source independently: a user-supplied
    # receipt cannot self-pin a changed higher-resolution neutral sculpt.
    original=checked_open(A,base);bo=verify_raw(A,original,r,False);eo=[original.objects[k]for k in A.NAMES if k!=A.BODY]
    need(evaluated_neutral(bo,eo)==q['source_evaluated_neutral_level3'],'Exact original actual level3 neutral differs from handoff receipt')
    s=checked_open(A,hand);scene_scope(s);b=verify_raw(A,s,r,True);eyes=[s.objects[k]for k in A.NAMES if k!=A.BODY];E=masks(b,n,o);need(mask_witness(E)==q['guide_mask_witness']and read_groups(b,E)==E,'Cold source guide mask mismatch');key_state(b);need(evaluated_neutral(b,eyes)==q['source_evaluated_neutral_level3'],'Cold actual neutral level3 differs')
    return r,n,o,q,E

def cold(A,base,rp,npth,opth,hand,hr,hrsha,out):
    r,n,o,q,E=verify_handoff(A,base,rp,npth,opth,hand,hr,hrsha);inputs(A,base,rp,npth,opth);pin(hand,q['handoff_blend_sha256']);pin(hr,hrsha);fresh(out);write(out/'cold-receipt.json',{'kind':'fate.standard_base.artist_handoff.cold.v1','handoff_receipt_sha256':hrsha,'handoff_blend_sha256':q['handoff_blend_sha256'],'exact_neutral_raw_and_level3_geometry':True,'exact_zero_key_and_guide_masks':True,'artist_accepted':False,'stageable':False});print('ACTUAL ZERO DELTA COLD VERIFIED')

def export_delta(A,base,rp,npth,opth,hand,hr,hrsha,edited,decl,declsha,out):
    r,n,o,q,E=verify_handoff(A,base,rp,npth,opth,hand,hr,hrsha);pin(decl,declsha);d=json.loads(decl.read_text())
    need(set(d)=={'kind','handoff_receipt_sha256','edited_blend_sha256','selected_key','artist_declared_author','artist_declared_intent'} and d['kind']=='fate.standard_base.artist_edit_declaration.v1'and d['handoff_receipt_sha256']==hrsha and d['selected_key']in REGIONS and all(isinstance(d[k],str)and 0<len(d[k].strip())<=512 for k in ('artist_declared_author','artist_declared_intent')),'Explicit single-key artist edit declaration required')
    pin(edited,d['edited_blend_sha256']);need(edited!=base and edited!=hand and d['edited_blend_sha256']!=q['handoff_blend_sha256'],'Actual separate edited copy required')
    s=checked_open(A,edited);scene_scope(s);b=verify_raw(A,s,r,True);eyes=[s.objects[k]for k in A.NAMES if k!=A.BODY];chosen=d['selected_key'];actual=read_groups(b,E,True);need(all(actual[k]==E[k]for k in E if k!=REGIONS[chosen]),'Only selected guide may be narrowed by artist')
    deltas=key_state(b,chosen)[chosen];need(all(int(row[0])in actual[REGIONS[chosen]]for row in deltas),'Artist edits exceed explicit chosen selection mask')
    # Do not infer geometry safety from raw delta export. Recheck actual neutral
    # evaluated geometry after making selected key zero only in disposable memory.
    b.data.shape_keys.key_blocks[chosen].value=0.;needs=evaluated_neutral(b,eyes);need(needs==q['source_evaluated_neutral_level3'],'Artist altered underlying evaluated neutral geometry')
    inputs(A,base,rp,npth,opth);pin(hand,q['handoff_blend_sha256']);pin(hr,hrsha);pin(edited,d['edited_blend_sha256']);pin(decl,declsha);fresh(out)
    write(out/'private-artist-delta.json',{'kind':'fate.standard_base.unreviewed_artist_delta.v1','source_base_sha256':BASE,'source_provenance':A.LIC,'handoff_blend_sha256':q['handoff_blend_sha256'],'handoff_receipt_sha256':hrsha,'artist_declaration_sha256':declsha,'artist_declared':d,'selected_guide_mask_witness':mask_witness({REGIONS[chosen]:actual[REGIONS[chosen]]}),'body_local_raw_vertex_delta_xyz_m':deltas,'actual_neutral_raw_and_evaluated_geometry_exact':True,'actual_nonzero_raw_delta_count':len(deltas),'geometry_endpoint_validated':False,'art_accepted':False,'native_accepted':False,'stageable':False})
    print('ACTUAL ARTIST DELTA EXPORTED PRIVATE; UNREVIEWED GEOMETRY')

if __name__=='__main__':
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count('--')==1,'Fresh background CLI only')
    f=sys.argv[1:sys.argv.index('--')];need(f[:-1]==['--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python'] and Path(f[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),'Exact isolated startup only')
    a=sys.argv[sys.argv.index('--')+1:];need((a[0],len(a))in [('create',7),('cold',10),('export_delta',13)],'Explicit create/cold/export_delta required');A=utility(Path(a[1]))
    if a[0]=='create':create(A,*map(Path,a[2:]))
    elif a[0]=='cold':cold(A,*map(Path,a[2:8]),a[8],Path(a[9]))
    else:export_delta(A,*map(Path,a[2:8]),a[8],Path(a[9]),Path(a[10]),a[11],Path(a[12]))
