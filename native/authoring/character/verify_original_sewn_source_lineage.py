"""Versioned source→unsigned-GLB sewing lineage and named identity companion gate.
A05 actual source witness can pass DCC lineage without any runtime admission.
The current native identity algorithm refuses this companion group; no signing,
asset mutation, Cook, art approval or new native schema is done here.
"""
import argparse, hashlib, json, math, struct
from collections import Counter, defaultdict
from pathlib import Path
from preflight_original_dcc_glb import GLB, expect, report
from migrate_original_full_head_expressions import primitive, nodes, rig, same_base, stream
from preflight_original_sewn_skin import rows, boundary, aperture_corners, seam
from review_original_body_v02_composition import collision_corners

ROLE={'head':('Fate_Head_Base_v01','Fate_Head_Skin'),'neck':('Fate_Neck_Interface_v01','Fate_Neck_Skin'),'body':('Fate_BaseBody_v01','Fate_BaseBody_Neutral')}
TARGETS={'head':['FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull','FATE_EXP_Smile'],
         'neck':['FATE_ID_ChinLength','FATE_ID_BodyShoulder'],
         'body':['FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild']}
ALL=set(TARGETS['head']+TARGETS['body']);ZERO=(0.,0.,0.)
GROUP={'schema':1,'kind':'fate.original.sewn_identity_companion_review.v1','controls':{
    'FATE_ID_ChinLength':{'owner':'Fate_Head_Base_v01','companion':'Fate_Neck_Interface_v01','source_companion_target':'FATE_ID_ChinLength'},
    'FATE_ID_BodyShoulder':{'owner':'Fate_BaseBody_v01','existing_dependents':['Fate_Original_Tailored_Vest','Fate_Original_Pleated_Skirt'],'companion':'Fate_Neck_Interface_v01','source_companion_target':'FATE_ID_BodyShoulder'}},
    'native_algorithm_support':False,'future_atomic_equal_control_weights_required':True,'native_body_fit_base_only_conflict':True,'native_rigid_head_face_field_conflict':True}

def sha(b):return hashlib.sha256(b).hexdigest()
def exact(path,digest):
    b=path.read_bytes();expect(sha(b)==digest,'Exact reviewed SHA256 required: '+path.name);return b

def f32(x):return struct.unpack('<f',struct.pack('<f',x))[0]
def native(v):return (v[0],v[2],-v[1])
def close(a,b,e=1e-6):return len(a)==len(b) and all(math.isfinite(x)and math.isfinite(y)and abs(x-y)<=e for x,y in zip(a,b))
def weight_close(a,b):return a.keys()==b.keys() and all(abs(a[k]-b[k])<=1e-7 for k in a)
def targets(v):return {k:tuple(v['targets'].get(k,ZERO)) for k in ALL}
def canonical_face(xs):return min(tuple(xs[i:]+xs[:i])for i in range(3))

def source_record(g,role):
    d=rows(g,ROLE[role][0]);return d,[tuple(d['indices'][i:i+3])for i in range(0,len(d['indices']),3)]

def source_ring(faces,positions,y,count):
    edges=Counter(tuple(sorted((a,b)))for t in faces for a,b in zip(t,t[1:]+t[:1]));adj=defaultdict(set)
    for (a,b),n in edges.items():
        if n==1:adj[a].add(b);adj[b].add(a)
    expect(all(len(v)==2 for v in adj.values()),'Source retained opening is not a simple ring')
    seen=set();rings=[]
    for start in sorted(adj):
        if start in seen:continue
        row=[start];seen.add(start);prev=None;cur=start
        while True:
            nxt=next(i for i in sorted(adj[cur]) if i!=prev)
            if nxt==start:break
            expect(nxt not in seen,'Repeated source ring vertex');seen.add(nxt);row.append(nxt);prev,cur=cur,nxt
        rings.append(row)
    chosen=[r for r in rings if len(r)==count and all(abs(positions[i][1]-y)<1e-6 for i in r)]
    expect(len(chosen)==1,'Exact authored source cut ring missing')
    r=chosen[0];start=min(r,key=lambda i:(-positions[i][2],abs(positions[i][0]),i));k=r.index(start);r=r[k:]+r[:k]
    if positions[r[1]][0]<positions[r[-1]][0]:r=[r[0]]+list(reversed(r[1:]))
    expect(positions[r[1]][0]>positions[r[-1]][0],'Ambiguous positive source contour direction')
    return r

def inspect_source(raw,r,w,cage,pose,physical,profile,physical_required):
    g=GLB(raw);expect(report(raw)['checks_pass'] and g.doc['extensions']['FATE_npr_expression']['version']==3,'Original explicit v3 source required')
    expect(r['source_glb_sha256']==w['source_glb_sha256']==pose['source_glb_sha256']==physical['source_glb_sha256']==sha(raw),'Exact source GLB lineage mismatch')
    expect(r['source_role_names']=={k:v[0]for k,v in ROLE.items()} and r['original_expression_mapping']==g.doc['extensions']['FATE_npr_expression'],'Original named role/expression mapping changed')
    expect(r['kind']=='unsigned_artist_sewn_original_v3_source_study' and w['kind']=='fate.original.sewn_source_export_witness.v1' and w['schema']==1 and
           not any((r['signed_runtime'],r['native_bound'],r['visual_accepted'],w['native_bound'],w['signed_runtime'],w['visual_accepted'],pose['visual_accepted'])) and
           pose['kind']=='actual_original_v3_sewn_source_pose_review' and pose['full_sewn_source_gate'] and pose['extended_executed'] and pose['extended_failures']==0 and pose['actual_seam_vertex_rows']==112,
           'Unaccepted independently reviewed source diagnostic required')
    expect(w['coordinate_space']=='gltf_y_up_x_z_minus_y' and set(w['roles'])==set(ROLE) and set(r['semantic_pieces'])==set(ROLE),'Missing actual semantic source witness')
    expect(cage['source_glb_sha256']==sha(raw) and cage['kind']=='original_v3_artist_sewn_anatomical_source','Exact artist bridge recipe required')
    prov=r['source_provenance'];expect(len(prov)==r['vertices'],'Incomplete continuous source lineage')
    actual={};groups={};global_rows={}
    for role,meta in ROLE.items():
        p=w['roles'][role];s=r['semantic_pieces'][role];ids=p['global_vertex_ids'];expected=s['global_vertex_ids']
        expect(p['node']==s['node']==meta[0] and p['material']==meta[1] and p['shape_keys']==s['shape_keys']==TARGETS[role] and
               ids==expected and len(ids)==len(set(ids))==len(p['vertices']) and all(type(i)is int and 0<=i<len(prov)for i in ids) and s['local']=={str(gid):i for i,gid in enumerate(ids)} and len(p['triangles'])==s['triangle_count'],
               'Named role, local→canonical lineage or two explicit static companion targets changed: '+role)
        groups[role]=set(ids);actual[role]={gid:(i,v)for i,(gid,v) in enumerate(zip(ids,p['vertices']))}
        for gid,v in zip(ids,p['vertices']):
            expect(set(v['targets'])==set(TARGETS[role]) and all(math.isfinite(x)for x in v['position']) and v['weights'] and abs(sum(v['weights'].values())-1)<1e-5,'Invalid actual witness row')
            if gid in global_rows:
                old=global_rows[gid];expect(tuple(v['position'])==tuple(old['position']) and weight_close(v['weights'],old['weights']) and all(close(targets(v)[k],targets(old)[k])for k in ALL),'Actual duplicate semantic source row differs')
            else:global_rows[gid]=v
        expect(all(len(t)==3 and all(type(c['local']) is int and 0<=c['local']<len(ids) and len(c['uv'])==2 and len(c['normal'])==3 for c in t)for t in p['triangles']),'Actual source corner lineage outside local role')
    expect(set(global_rows)==set(range(len(prov))) and not groups['head']&groups['body'],'Canonical union or direct Head/Body overlap')
    old_global={};retained_counts={};old_triangles={};rings={};max_uv=0.;max_delta=0.;protected_eye_count=0
    for role in ('head','body'):
        src,tri=source_record(g,role);mp=r['source_raw_vertex_to_continuous'][role];ret=r['source_retained_triangles'][role];removed=r['source_removed_cap_triangles'][role]
        expect(len(mp)==len(src['pos']) and len(set(ret))==len(ret) and len(set(removed))==len(removed) and set(ret).isdisjoint(removed) and set(ret)|set(removed)==set(range(len(tri))), 'Incomplete exact retained/removed source triangle partition')
        cut=cage['head_cut_height_m'] if role=='head' else cage['body_open_cap_height_m']
        expected=[ti for ti,t in enumerate(tri) if all(src['pos'][i][1]>=cut-1e-6 for i in t)] if role=='head' else [ti for ti,t in enumerate(tri)if all(src['pos'][i][1]<=cut+1e-6 for i in t)]
        expect(ret==expected,'Unexpected retained old source triangle selection')
        used={i for t in ret for i in tri[t]};expect({i for i,gid in enumerate(mp)if gid is not None}==used,'Source raw vertex map includes discarded or omits retained vertices')
        reverse=defaultdict(list)
        for i in sorted(used):
            gid=mp[i];expect(type(gid)is int and gid in groups[role],'Original retained row mapped outside role');reverse[gid].append(i)
            v=actual[role][gid][1];expect(tuple(v['position'])==tuple(src['pos'][i]) and weight_close(v['weights'],src['weights'][i]),'Original retained position/skin changed')
            row={k:tuple(src['targets'][k][i])if k in src['targets']else ZERO for k in ALL}
            expect(all(close(targets(v)[k],row[k])for k in ALL),'Original retained shape endpoint changed')
            max_delta=max(max_delta,max(abs(a-b)for k in ALL for a,b in zip(targets(v)[k],row[k])))
            if gid in old_global:expect(old_global[gid]==(tuple(src['pos'][i]),src['weights'][i],row),'Source weld joined unlike original rows')
            else:old_global[gid]=(tuple(src['pos'][i]),src['weights'][i],row)
        for gid,isrc in reverse.items():expect(prov[gid]=={'role':role,'source_vertices':isrc},'Original source provenance array differs')
        wt=w['roles'][role]['triangles'];mapped=[]
        for j,ti in enumerate(ret):
            t=tri[ti];corners=wt[j];expect(tuple(w['roles'][role]['global_vertex_ids'][c['local']]for c in corners)==tuple(mp[i]for i in t),'Retained oriented triangle/global lineage changed')
            mapped.append(tuple(mp[i]for i in t))
            for c,i in zip(corners,t):
                expect(close(c['uv'],src['uv'][i],2e-7),'Original retained UV corner changed');max_uv=max(max_uv,max(abs(a-b)for a,b in zip(c['uv'],src['uv'][i])))
        rings[role]=source_ring(mapped,{gid:old_global[gid][0]for gid in reverse},cut,cage['expected_head_boundary_vertices'] if role=='head' else cage['expected_body_boundary_vertices'])
        retained_counts[role]=len(ret);old_triangles[role]=(src,tri,set(ret))
        if role=='head':
            ed,_=boundary(src);eyes={x for e in ed for x in e};incident={j for j,t in enumerate(tri) if any(src['pos'][i]in eyes for i in t)}
            expect(incident<=set(ret),'Original eye-adjacent source triangle removed');protected_eye_count=len(incident)
    # Artist bridge semantic rows derive exactly from explicit closed source
    # contours and authored bridge interpolation. No guessed vertex index.
    specs={o['name']:o for o in cage['artist_loops']};expect(set(specs)=={'JawShoulder','ChinNeckTurn','UpperNeckSupport'},'Unknown artist loop')
    def sample(ring,f,key):
        x=f*len(ring);i=int(x);u=x-i;a=old_global[ring[i%len(ring)]][2][key];b=old_global[ring[(i+1)%len(ring)]][2][key];return [x+(y-x)*u for x,y in zip(a,b)]
    bridge=set(range(len(prov)))-set(old_global);loop_rows=defaultdict(set)
    for gid in bridge:
        pr=prov[gid];expect(pr['role']=='artist_bridge' and pr['loop']in specs,'Missing explicit artist bridge source lineage')
        sp=specs[pr['loop']];i=pr['ordinal'];expect(type(i)is int and 0<=i<sp['count'] and i not in loop_rows[pr['loop']],'Duplicate/unbounded artist bridge ordinal');loop_rows[pr['loop']].add(i)
        frac=i/sp['count'];hm=sp['head_morph_weight'];bm=sp['body_morph_weight'];hw=sp['head_weight']
        expect(pr['source_head_boundary_fraction']==pr['source_body_boundary_fraction']==frac and pr['head_morph_weight']==hm and pr['body_morph_weight']==bm,'Artist bridge interpolation factors changed')
        v=global_rows[gid];expect(weight_close(v['weights'],{'Fate_Head':f32(hw),'Fate_Neck':f32(1-hw)}),'Artist bridge named weight not exact')
        for k in ALL:
            desired=[a*hm+b*bm for a,b in zip(sample(rings['head'],frac,k),sample(rings['body'],frac,k))]
            expect(close(targets(v)[k],desired),'Artist bridge explicit morph correspondence changed: '+k)
    expect(all(loop_rows[k]==set(range(v['count']))for k,v in specs.items()),'Incomplete artist bridge loop provenance')
    # Actual canonical seam receipt proves shared rows and intended normal.
    seam_counts={};seam_normals={};seam_delta=0.;normal_error=0.
    expect([s['name']for s in r['explicit_seams']]==['head_neck','neck_body'],'Exact two expected seam roles')
    for sr,expected_roles,count in zip(r['explicit_seams'],(('head','neck'),('neck','body')),(64,48)):
        expect(tuple(sr['roles'])==expected_roles and len(sr['vertices'])==count,'Wrong semantic seam role/cardinality')
        overlap=groups[expected_roles[0]]&groups[expected_roles[1]];expect({v['continuous_vertex']for v in sr['vertices']}==overlap and len(overlap)==count,'Explicit seam not complete role overlap')
        for row in sr['vertices']:
            gid=row['continuous_vertex'];v=global_rows[gid];expect(tuple(v['position'])==native(row['position']) and weight_close(v['weights'],{k:f32(x)for k,x in row['weights'].items()}) and row['provenance']==prov[gid],'Canonical seam position/skin/provenance altered')
            expect(set(row['morph_deltas'])==ALL and all(close(targets(v)[k],native(row['morph_deltas'][k]))for k in ALL),'Canonical seam morph rows altered')
            expect(all(close(targets(v)[k],ZERO,1e-8)for k in ('FATE_EXP_Smile','FATE_ID_JawTaper','FATE_ID_CheekFull','FATE_ID_BodyWaist','FATE_ID_BodyLegBuild')),'Unexpected dynamic or unrelated static seam target')
            for role in expected_roles:
                j=actual[role][gid][0];expect(row['semantic_vertices'][role]==j,'Explicit seam local ownership altered')
                corners=[c for t in w['roles'][role]['triangles'] for c in t if c['local']==j]
                expect(corners,'Missing actual semantic seam corner')
                nn=native(row['normal']);err=max(math.dist(c['normal'],nn)for c in corners);normal_error=max(normal_error,err)
                expect(err<.003,'Actual DCC seam normal quantization exceeds reviewed bound')
                seam_normals[(role,j)]=nn
            seam_delta=max(seam_delta,max(math.dist(targets(v)[k],native(row['morph_deltas'][k]))for k in ALL))
        seam_counts[sr['name']]=count
    expect(all(close(targets(v)['FATE_EXP_Smile'],ZERO,1e-8)for _,v in actual['neck'].values()),'New Neck dynamic expression not explicit')
    # Derive exact source mixed-support band from actual changed triangles.
    # This is metadata for the future native v1 review, not a free range slider.
    support=[];support_triangles=0
    for role in ('head','neck'):
        piece=w['roles'][role]
        for tri in piece['triangles']:
            v=[piece['vertices'][c['local']]for c in tri]
            moved=any(not close(targets(x)[k],ZERO,1e-8)for x in v for k in ('FATE_ID_ChinLength','FATE_ID_BodyShoulder'))
            mixed=role=='neck' or any(set(x['weights'])!={'Fate_Head'}for x in v)
            if not(moved and mixed):continue
            expect(all(set(x['weights'])<={'Fate_Head','Fate_Neck'}and close(targets(x)['FATE_EXP_Smile'],ZERO,1e-8)for x in v),'Actual changed mixed support touches unrelated bone/expression')
            support.extend(x['position']for x in v);support_triangles+=1
    expect(support,'Missing actual changed mixed support region')
    support_bounds=[min(v[1]for v in support),max(v[1]for v in support)]
    expect(1.2<=support_bounds[0]<support_bounds[1]<=1.8 and support_bounds[1]-support_bounds[0]<=.12 and max(abs(v[0])for v in support)<=.10,'Actual mixed support region outside bounded native contract')
    # Actual lower contact region is source-derived, not a copied index table.
    cfg=profile['materials']['Fate_Original_Pleated_Skirt']['garment_contact'];bounds=cfg['body_bounds']
    expect(cfg['body_slot']==ROLE['body'][1] and cfg.get('jolt_cloth') and 'jolt_authored_cage'not in cfg,'Expected exact original automatic skirt physical profile')
    src,tri,ret=old_triangles['body'];selected={j for j,t in enumerate(tri)if max(src['pos'][i][1]for i in t)>bounds[0] and min(src['pos'][i][1]for i in t)<bounds[1] and min(abs(src['pos'][i][0])for i in t)<bounds[2]}
    expect(selected and selected<=ret,'Retired a signed lower physical body triangle')
    expect(physical['kind']=='separate_original_closed_physical_body_reference_not_bound' and physical['source_body_node']==ROLE['body'][0] and physical['old_source_raw_vertex_to_render_continuous']==r['source_raw_vertex_to_continuous']['body'] and physical['closed_original_source_triangles']==len(tri) and physical['rendered_open_body_triangles']==len(ret),'Actual separate physical reference lineage altered')
    _,_,_,body_primitive=primitive(g,ROLE['body'][0]);body_digest=sha(json.dumps({'primitive':body_primitive,'positions':src['pos'],'indices':tri},separators=(',',':')).encode())
    expect(body_digest==physical['actual_source_body_geometry_sha256'],'Original closed physical source geometry hash changed')
    original_corners=collision_corners(g,bounds);required_corners=collision_corners(GLB(physical_required),bounds)
    expect(len(selected)==sum(original_corners.values()),'Actual lower contact count mismatch')
    result={'schema':1,'kind':'fate.original.sewn_source_lineage_review.v1','source_glb_sha256':sha(raw),'physical_required_source_sha256':sha(physical_required),'original_source_retained_triangles':retained_counts,'protected_original_eye_incident_triangles':protected_eye_count,'artist_bridge_vertices':len(bridge),'seam_counts':seam_counts,'max_source_uv_delta':max_uv,'max_source_morph_delta_m':max_delta,'max_source_seam_morph_delta_m':seam_delta,'max_actual_DCC_normal_error':normal_error,'source_lower_contact_triangle_count':sum(original_corners.values()),'required_lower_contact_triangle_count':sum(required_corners.values()),'source_lower_contact_triangles_retained':True,'source_matches_required_physical_lower_corners':original_corners==required_corners,'identity_companion_group':GROUP,'actual_mixed_support_y_bounds':support_bounds,'actual_mixed_support_triangles':support_triangles,'actual_export_verified':False,'native_admission':False,'native_cook_verified':False,'signed_runtime':False,'visual_accepted':False}
    return result,seam_normals

def verify_export(raw,candidate,w,mapping,review,seam_normals,physical_profile,physical_required):
    """Future actual unsigned export only, requires explicit split vertex lineage.
    New Neck catalog comes exclusively from this versioned reviewed source;
    the default seam gate still refuses unreviewed catalog changes.
    """
    a,b=GLB(raw),GLB(candidate);expect(mapping['schema']==1 and mapping['kind']=='fate.original.sewn_export_map.v1' and mapping['source_blend_sha256']==w['source_blend_sha256'] and mapping['candidate_glb_sha256']==sha(candidate),'Exact versioned actual export map required')
    expect(set(mapping['roles'])==set(ROLE) and mapping['identity_companion_group']==GROUP and mapping['actual_mixed_support_y_bounds']==review['actual_mixed_support_y_bounds'] and mapping['signed_runtime'] is False,'Explicit two-control companion group and unsigned role map required')
    expect(rig(a)==rig(b) and nodes(a).keys()==nodes(b).keys() and b.doc.get('extensions',{}).get('FATE_npr_expression')==a.doc['extensions']['FATE_npr_expression'],'Original named rig/expression/role inventory changed')
    for key in ('materials','textures','samplers','images'):expect(a.doc.get(key)==b.doc.get(key),'Original material metadata changed: '+key)
    for im in a.doc.get('images',[]):
        _,ao,az=a.view(im['bufferView']);_,bo,bz=b.view(im['bufferView']);expect(a.buf[ao:ao+az]==b.buf[bo:bo+bz],'Original material image bytes changed')
    for name in nodes(a):
        if name in {v[0]for v in ROLE.values()}:continue
        same_base(a,b,name);_,an,am,ap=primitive(a,name);_,bn,bm,bp=primitive(b,name)
        expect({k:v for k,v in an.items()if k!='mesh'}=={k:v for k,v in bn.items()if k!='mesh'} and am.get('extras')==bm.get('extras') and [{k:stream(a,i)for k,i in t.items()}for t in ap.get('targets',[])]==[{k:stream(b,i)for k,i in t.items()}for t in bp.get('targets',[])], 'Unreviewed retained material/target/owner changed')
    actual={};counts={}
    for role,(name,slot) in ROLE.items():
        d=rows(b,name);actual[role]=d;src=w['roles'][role];mp=mapping['roles'][role]
        _,_,m,p=primitive(b,name)
        expect(mp['node']==name and mp['material']==slot and b.doc['materials'][p['material']]['name']==slot and list(d['targets'])==TARGETS[role], 'Export semantic role/target catalog changed')
        em=mp['export_to_source_local'];expect(len(em)==len(d['pos']) and all(type(i)is int and 0<=i<len(src['vertices'])for i in em) and set(em)==set(range(len(src['vertices']))),'Export vertex split lineage incomplete')
        # Actual exported row matches explicit source witness. The authored
        # source floats survive Y-up conversion; morph endpoints may round
        # when a Blender float32 absolute key subtracts neutral.
        for i,j in enumerate(em):
            v=src['vertices'][j]
            expect(tuple(d['pos'][i])==tuple(v['position']) and weight_close(d['weights'][i],v['weights']) and all(close(d['targets'][k][i],v['targets'][k])for k in TARGETS[role]),'Actual export position/skin/morph row mismatch')
        # Oriented source-local triangle + corner UV mapping, not an exported
        # vertex order assumption. Normalize UV to float32 and tolerate only
        # a single 2e-7 UV quantization bin for generic new bridge corners.
        def uvkey(v):return tuple(round(x*1e6)for x in v)
        src_faces=defaultdict(list)
        for t in src['triangles']:
            c=[(q['local'],uvkey(q['uv']))for q in t];k=canonical_face(c);r=min(range(3),key=lambda i:tuple(c[i:]+c[:i]));src_faces[k].append(t[r:]+t[:r])
        ix=d['indices'];export_count=0
        for q in range(0,len(ix),3):
            ids=ix[q:q+3];c=[(em[i],uvkey(d['uv'][i]))for i in ids];k=canonical_face(c);r=min(range(3),key=lambda i:tuple(c[i:]+c[:i]));ids=ids[r:]+ids[:r]
            alternatives=src_faces[k];matched=None
            for t in alternatives:
                if all(close(d['uv'][i],corner['uv'],2e-7) and close(d['norm'][i],seam_normals.get((role,em[i]),corner['normal']),1e-6 if (role,em[i])in seam_normals else .003)for i,corner in zip(ids,t)):
                    matched=t;break
            expect(matched is not None,'Exported triangle winding/UV0/normal lineage mismatch');alternatives.remove(matched);export_count+=1
        expect(not any(src_faces.values()) and export_count==len(src['triangles']),'Missing or duplicate actual oriented export triangle')
        counts[role]={'source_vertices':len(src['vertices']),'export_vertices':len(em),'triangles':export_count,'uv_splits':len(em)-len(src['vertices'])}
    # Strong existing geometry-side checks: exact paired seam normals/skin/
    # all static+dynamic delta rows, full manifold links, original eyes.
    h,n,body=actual['head'],actual['neck'],actual['body'];seam(h,n,'Head↔Neck');seam(n,body,'Neck↔Body')
    he,_=boundary(h);ne,_=boundary(n);be,_=boundary(body);old=rows(a,ROLE['head'][0]);oe,_=boundary(old)
    expect(set(ne)==(set(ne)&set(he))|(set(ne)&set(be)) and set(be)<=set(ne) and set(he)-set(ne)==set(oe) and aperture_corners(old,oe)==aperture_corners(h,oe),'Actual export changed protected eye corners or created unrelated seam opening')
    bounds=physical_profile['materials']['Fate_Original_Pleated_Skirt']['garment_contact']['body_bounds']
    expect(collision_corners(b,bounds)==collision_corners(a,bounds)==collision_corners(GLB(physical_required),bounds),'Actual export lower physical region violates exact required independent body closure')
    expect('FATE_EXP_Smile'not in actual['body']['targets'] and not any(k.startswith('FATE_EXP_')for k in actual['neck']['targets']),'Unexpected dynamic body/neck target')
    result=dict(review);result['actual_export_verified']=True;result['candidate_glb_sha256']=sha(candidate);result['export_counts']=counts
    # This is NOT generic native admission: BodyFit v1 rejects Neck BodyGirth
    # and ApplyAuthoredMorphs rejects blended nonrigid Head/Neck changed rows.
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('source','study','cage','witness','physical-profile','required-physical-source','output'):p.add_argument('--'+k,required=True,type=Path)
    for k in ('study-receipt-sha256','pose-receipt-sha256','witness-sha256','profile-sha256','required-physical-sha256'):p.add_argument('--'+k,required=True)
    for k in ('candidate','export-map'):p.add_argument('--'+k,type=Path)
    p.add_argument('--export-map-sha256')
    a=p.parse_args()
    try:
        raw=a.source.read_bytes();rraw=exact(a.study/'sewn-study-receipt.json',a.study_receipt_sha256);r=json.loads(rraw);praw=exact(a.study/'extended-pose-review.json',a.pose_receipt_sha256);pose=json.loads(praw)
        wraw=exact(a.witness,a.witness_sha256);w=json.loads(wraw)
        expect(w['source_study_receipt_sha256']==a.study_receipt_sha256 and w['source_pose_receipt_sha256']==a.pose_receipt_sha256 and w['source_blend_sha256']==r['editable_blender_sha256']==pose['editable_blender_sha256'], 'Witness receipt/source digest mismatch')
        exact(a.study/'artist-sewn-continuous.blend',r['editable_blender_sha256']);physical=json.loads(exact(a.study/'physical-contact-source.json',r['physical_contact_reference_sha256']));cage=json.loads(exact(a.cage,r['artist_cage_sha256']));profile=json.loads(exact(a.physical_profile,a.profile_sha256));required=exact(a.required_physical_source,a.required_physical_sha256)
        result,seam_normals=inspect_source(raw,r,w,cage,pose,physical,profile,required)
        result.update({'study_receipt_sha256':a.study_receipt_sha256,'pose_receipt_sha256':a.pose_receipt_sha256,'source_witness_sha256':a.witness_sha256,'physical_profile_sha256':a.profile_sha256})
        expect(bool(a.candidate)==bool(a.export_map)==bool(a.export_map_sha256),'Candidate, explicit export map and reviewed map SHA must be supplied together')
        if a.candidate:
            mapping=json.loads(exact(a.export_map,a.export_map_sha256));expect(mapping['source_witness_sha256']==a.witness_sha256,'Export map not bound to exact actual source witness');result=verify_export(raw,a.candidate.read_bytes(),w,mapping,result,seam_normals,profile,required);result['export_map_sha256']=a.export_map_sha256
        with a.output.open('x')as f:json.dump(result,f,indent=2);f.write('\n')
        print(json.dumps(result,indent=2))
    except (ValueError,KeyError,IndexError,OSError,TypeError) as e:p.exit(1,'Sewn source lineage rejected: '+str(e)+'\n')
if __name__=='__main__':main()
