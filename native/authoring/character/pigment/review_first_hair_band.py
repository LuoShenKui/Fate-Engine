#!/usr/bin/env python3
"""Read-only technical preflight for first HairBand authoring on an exact GLB.
No asset or material writer, signing, shader changes or art acceptance.
"""
import argparse,json,math,sys
from pathlib import Path
import assemble_pigment_bundle as A
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from preflight_original_dcc_glb import GLB,array_item
from prove_original_dcc_uv0 import runtime_stream
from review_base_color_revision import exact,document

ROLE={'Fate_Hair_Base':'HairBase','Fate_Hair_Detail':'HairDetail'}
N=256

def occupancy(corners,triangles,budget):
    uv=[p[-2:]for p in corners];mask=set();interior=set();alias=set();degenerate=0
    A.need(all(all(math.isfinite(x) and -1e-6<=x<=1.000001 for x in p)for p in uv),'Actual UV0 outside finite [0,1]')
    for tri in triangles:
        (ax,ay),(bx,by),(cx,cy)=[uv[i]for i in tri];den=(bx-ax)*(cy-ay)-(by-ay)*(cx-ax)
        if abs(den)<1e-12:degenerate+=1;continue
        x0=max(0,math.floor(min(ax,bx,cx)*N));x1=min(N,math.ceil(max(ax,bx,cx)*N));y0=max(0,math.floor(min(ay,by,cy)*N));y1=min(N,math.ceil(max(ay,by,cy)*N))
        budget-=max(0,x1-x0)*max(0,y1-y0);A.need(budget>=0,'Bounded UV coverage work exceeded')
        for y in range(y0,y1):
            for x in range(x0,x1):
                qx=(x+.5)/N-ax;qy=(y+.5)/N-ay;s=(qx*(cy-ay)-qy*(cx-ax))/den;t=((bx-ax)*qy-(by-ay)*qx)/den
                if s>=-1e-8 and t>=-1e-8 and s+t<=1+1e-8:mask.add(y*N+x)
                if s>1e-8 and t>1e-8 and s+t<1-1e-8:
                    cell=y*N+x
                    if cell in interior:alias.add(cell)
                    interior.add(cell)
    return mask,degenerate,len(alias),budget,[(min(x[i]for x in uv),max(x[i]for x in uv))for i in (0,1)]

def layout(raw,profile_raw,slot):
    g=GLB(raw);d=g.doc;profile=document(profile_raw)
    A.need(profile.get('version')==1 and slot in profile['materials'],'Exact v1 existing material slot required')
    mats=[(i,m)for i,m in enumerate(d['materials'])if m.get('name')==slot];A.need(len(mats)==1,'Unique canonical material required');si,mat=mats[0];auth=profile['materials'][slot]
    pbr=mat.get('pbrMetallicRoughness',{});base=pbr.get('baseColorTexture');base_image=None
    if base is not None:
        A.need(set(base)<= {'index','texCoord'} and base.get('texCoord',0)==0,'Existing base texture is not plain UV0')
        tex=array_item(d['textures'],base['index'],'base texture');image=array_item(d['images'],tex['source'],'base image');base_image=image.get('name')
        A.need('bufferView'in image and 'uri'not in image,'Base texture not embedded')
    rows=[];coverage=[];budget=50_000_000;owner_meshes=set();all_primitives={(mi,pi)for mi,m in enumerate(d['meshes'])for pi,p in enumerate(m['primitives'])if p.get('material')==si}
    A.need(0<len(all_primitives)<=32,'Bounded material primitive owner inventory required')
    for ni,node in enumerate(d['nodes']):
        if 'mesh'not in node:continue
        mi=node['mesh'];matches=[pi for m,pi in all_primitives if m==mi]
        if not matches:continue
        A.need(len(matches)==1 and matches[0]==0 and len(d['meshes'][mi]['primitives'])==1 and 'skin'in node and mi not in owner_meshes,'Material owner must be one unique skinned primitive per node')
        owner_meshes.add(mi);p=d['meshes'][mi]['primitives'][0];name=node.get('name');A.need(isinstance(name,str) and name,'Owner must be named')
        A.need(all(not k.startswith('TEXCOORD_') or k=='TEXCOORD_0' for k in p['attributes']),'Ambiguous multiple UV sets')
        stream=runtime_stream(g,name,slot);A.need(stream is not None,'Actual material owner lacks UV0');info,corners,tris=stream
        A.need(info['glb_node_index']==ni and info['glb_mesh_index']==mi,'Actual owner changed during UV review')
        mask,degen,alias,budget,extent=occupancy(corners,tris,budget);A.need(mask,'Owner has no sampled UV area')
        rows.append({'export_node':name,**info,'uv_min':[x[0]for x in extent],'uv_max':[x[1]for x in extent],'uv_degenerate_triangles':degen,'sampled_uv_centers':len(mask),'sampled_interior_alias_centers':alias});coverage.append(mask)
    A.need({(r['glb_mesh_index'],r['glb_primitive_index'])for r in rows}==all_primitives,'Material has unowned or unreviewed primitive')
    overlaps=[]
    for i in range(len(rows)):
        for j in range(i+1,len(rows)):
            both=len(coverage[i]&coverage[j]);union=len(coverage[i]|coverage[j]);overlaps.append({'a':rows[i]['export_node'],'b':rows[j]['export_node'],'overlap_centers':both,'union_centers':union,'fraction_smaller':both/min(len(coverage[i]),len(coverage[j]))})
    alpha=mat.get('alphaMode','OPAQUE');semantic=auth.get('semantic')
    result={'version':1,'kind':'first_hair_band_material_preflight','glb_sha256':A.sha(raw),'profile_sha256':A.sha(profile_raw),'slot':slot,'semantic':semantic,'alpha':alpha,'base_image_declared_name':base_image,'existing_hair_band':'hair_band'in auth,'eye_catchlight_eligible':semantic=='Eye' and alpha=='BLEND' and base is not None,'owners':rows,'uv_center_grid':N,'pair_sampled_overlap':overlaps,'overlap_estimate_only':True,'signed_runtime_materials':False,'runtime_accepted':False,'visual_accepted':False,'writes_performed':False}
    return result

def verify_sources(raw,summary,groups,receipt):
    digest=A.sha(raw);proof=receipt['uv0_correspondence'];slot=summary['slot'];role=ROLE[slot]
    A.need(receipt['schema']==1 and receipt['glb_sha256']==digest and proof['version']==1 and proof['glb_sha256']==digest and receipt['rig_rest_preserved'] is True and receipt['preflight']['checks_pass'] is True and receipt['preflight']['asset_sha256']==digest and A.digest(receipt['source_sha256']) and A.digest(receipt['mapping_sha256']),'Binder digest/preflight mismatch')
    owners={r['export_node']:r for r in summary['owners']};A.need(set(groups)==set(owners),'All actual material owners need explicit reviewed maps; no partial selection')
    out=[]
    for node,row in sorted(owners.items()):
        group=groups[node];u=group['uv'];A.need(u['material_role']==role and set(group['maps'])=={'hair_band_draft'},'Only exact canonical HairBand scalar drafts admitted')
        matches=[r for r in proof['meshes']if r['export_node']==node];declared=[r for r in receipt['meshes']if r['export_node']==node];A.need(len(matches)==len(declared)==1,'Unique source binder record required for each owner')
        r=matches[0]
        for q in (r,declared[0]):A.need(q['source_object']==group['source_object'] and q['material_role']==role and q['canonical_material']==slot,'Source/role/slot mismatch')
        A.need(r['status']=='verified' and r['neutral_geometry_sha256']==u['reviewed_neutral_geometry_sha256'] and all(r[k]==u[k]for k in ('uv_layer','uv_topology_sha256','uv_stats')) and A.digest(r['triangle_correspondence_sha256']),'Source UV correspondence mismatch')
        A.need(all(r[k]==row[k]for k in ('glb_node_index','glb_mesh_index','glb_primitive_index','glb_material_index','export_vertex_count','export_triangle_count','export_stream_sha256')) and r['source_triangle_count']==row['export_triangle_count'] and r['source_corner_count']==3*row['export_triangle_count'] and 0<=r['split_source_vertex_count']<=u['uv_stats']['vertices'],'Actual exported UV0 stream or correspondence counts changed')
        m=group['maps']['hair_band_draft'];out.append({'export_node':node,'source_object':group['source_object'],'source_uv_sha256':u['uv_topology_sha256'],'neutral_geometry_sha256':u['reviewed_neutral_geometry_sha256'],'triangle_correspondence_sha256':r['triangle_correspondence_sha256'],'map_sha256':A.sha(m['raw']),'pixel_sha256':m['record']['reviewed_rgba_pixel_sha256'],'width':m['record']['width'],'height':m['record']['height']})
    return out

def preflight(raw,profile_raw,slot,policy='independent',groups=None,receipt=None,draft_sha=None,binder_sha=None,approve_common=None):
    out=layout(raw,profile_raw,slot);out['technical_preflight_pass']=False;out['policy']=policy
    A.need(policy in ('independent','common-mask'),'Explicit owner policy required')
    if out['semantic']=='Eye':
        out['refusal']='Eye catchlight is opaque or lacks textured blended overlay' if not out['eye_catchlight_eligible'] else 'Eye overlay is eligible for separate review; this is HairBand only';return out
    if slot not in ROLE or out['semantic']!='Hair' or out['alpha']!='OPAQUE' or not out['base_image_declared_name'] or out['existing_hair_band']:
        out['refusal']='First HairBand stage requires existing opaque canonical textured Hair slot without a band';return out
    if len(out['owners'])>1 and policy=='independent':
        out['refusal']='Shared material requires a single explicitly reviewed common mask or separately reviewed independent material/UV layout; sampled non-overlap is not proof';return out
    if groups is None or receipt is None:
        out['refusal']='No reviewed artist scalar draft and exact source-to-runtime UV receipt supplied';return out
    A.need(A.digest(draft_sha) and A.digest(binder_sha),'Exact reviewed draft and binder digests required')
    out['source_bindings']=verify_sources(raw,out,groups,receipt);out['draft_manifest_sha256']=draft_sha;out['binder_receipt_sha256']=binder_sha
    # Deterministic existing assembler output is the exact clean Gray8 resource.
    assembled,blobs=A.assemble(groups,draft_sha);A.need(not assembled['blocked'] and not assembled['incomplete'] and len(assembled['resources'])==len(out['owners']) and all(r['resource_kind']=='hair_band_gray8' and A.sha(blobs[r['path']])==r['sha256'] for r in assembled['resources']),'Reviewed scalar assembly mismatch')
    out['resource_sha256s']=[r['sha256']for r in assembled['resources']]
    if policy=='common-mask':
        A.need(len(set(out['resource_sha256s']))==1,'Common mask must be byte-identical reviewed Gray8 across every material owner')
        # All owner geometry, actual UV stream, alias estimate, source/paint
        # digests are included. Explicit review hash is not artist approval.
        approval=A.sha(A.json_bytes(out));out['common_mask_review_sha256']=approval
        if approve_common!=approval:
            out['refusal']='Explicit exact common-mask review digest missing or stale (includes UV alias/degen inventory)';return out
    else:
        A.need(len(out['owners'])==1,'Independent owner policy requires unique material owner')
        if out['owners'][0]['uv_degenerate_triangles'] or out['owners'][0]['sampled_interior_alias_centers']:
            out['refusal']='UV-degenerate or sampled aliased triangles need separately explicit common-mask layout review';return out
    out['technical_preflight_pass']=True;return out

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--glb',type=Path,required=True);p.add_argument('--glb-sha256',required=True);p.add_argument('--profile',type=Path,required=True);p.add_argument('--profile-sha256',required=True);p.add_argument('--slot',required=True);p.add_argument('--policy',choices=('independent','common-mask'),default='independent');p.add_argument('--draft',type=Path);p.add_argument('--draft-sha256');p.add_argument('--binder',type=Path);p.add_argument('--binder-sha256');p.add_argument('--approve-common-mask-sha256');a=p.parse_args()
    try:
        raw=exact(a.glb,a.glb_sha256,128*1024*1024);profile=exact(a.profile,a.profile_sha256,8*1024*1024);groups=receipt=None
        if any((a.draft,a.draft_sha256,a.binder,a.binder_sha256)):
            A.need(all((a.draft,a.draft_sha256,a.binder,a.binder_sha256)),'Supply complete exact draft and binder review inputs');groups=A.load_reviewed_bundle(a.draft,a.draft_sha256);receipt=document(exact(a.binder,a.binder_sha256,8*1024*1024))
        result=preflight(raw,profile,a.slot,a.policy,groups,receipt,a.draft_sha256,a.binder_sha256,a.approve_common_mask_sha256)
        print(A.json_bytes(result).decode(),end='');return 0 if result['technical_preflight_pass'] else 2
    except (ValueError,KeyError,IndexError,TypeError,OSError) as e:
        print('First HairBand preflight refused: '+str(e),file=sys.stderr);return 2
if __name__=='__main__':raise SystemExit(main())
