#!/usr/bin/env python3
"""Validate an independently authored connected skin source -> semantic GLB split.
Reuse existing original seam topology/skin checks; no native binding or signing.
"""
import argparse,hashlib,json,math,struct,sys
from pathlib import Path
from collections import defaultdict
from preflight_original_dcc_glb import GLB,expect
from preflight_original_sewn_skin import boundary,seam,rows,EPS_WEIGHT,EPS_DELTA
from migrate_original_full_head_expressions import primitive

ROLE_NAMES=('head','neck','body')
APERTURES=('eye_aperture_L','eye_aperture_R','mouth_aperture')
ZERO=(0.,0.,0.)
# Source→export numeric representation allowances, distinct from strict exported
# seam normals EPS_NORMAL=1e-6. Source positions must be exact float32 values.
UV_EPS=2e-7
SOURCE_NORMAL_EPS=1e-4

def sha(b):return hashlib.sha256(b).hexdigest()
def exact(raw,digest):expect(isinstance(digest,str) and len(digest)==64 and sha(raw)==digest,'Exact reviewed input digest mismatch')
def read(path,limit):
    expect(path.is_file() and not path.is_symlink() and 0<path.stat().st_size<=limit,'Choose bounded ordinary local input file')
    raw=path.read_bytes();expect(len(raw)==path.stat().st_size,'Input changed while reading');return raw

def document(raw):
    def unique(pairs):
        d={}
        for k,v in pairs:expect(k not in d,'Duplicate JSON key');d[k]=v
        return d
    return json.loads(raw,object_pairs_hook=unique,parse_constant=lambda _ :(_ for _ in ()).throw(ValueError('Nonfinite JSON')))
def finite(v,n):return isinstance(v,(tuple,list)) and len(v)==n and all(type(x) in (int,float) and math.isfinite(x)for x in v)
def delta_close(a,b,eps):return finite(a,len(b)) and all(abs(x-y)<=eps for x,y in zip(a,b))
def weights_close(a,b):return all(abs(a.get(k,0)-b.get(k,0))<=EPS_WEIGHT for k in a.keys()|b.keys())
def edge(a,b):return tuple(sorted((a,b)))
def cycle(t):t=tuple(t);return min(t[i:]+t[:i]for i in range(len(t)))
def cycle_edges(ids):
    expect(isinstance(ids,list) and len(ids)>=3 and len(set(ids))==len(ids) and all(type(i)is int and i>=0 for i in ids),'Explicit aperture must be one ordered simple loop')
    return {edge(a,b)for a,b in zip(ids,ids[1:]+ids[:1])}

def role_rows(w,roles):
    vertices=w['vertices'];target_names=w['target_names'];result={k:dict(pos=[],norm=[],uv=[],weights=[],targets={n:[]for n in target_names},indices=[])for k in roles}
    for tri in w['triangles']:
        if tri['role']not in roles:continue
        result_row=result[tri['role']]
        for c in tri['corners']:
            v=vertices[c['vertex']];result_row['indices'].append(len(result_row['pos']));result_row['pos'].append(tuple(v['position']));result_row['norm'].append(tuple(c['normal']));result_row['uv'].append(tuple(c['uv']));result_row['weights'].append(v['weights'])
            for n in target_names:result_row['targets'][n].append(tuple(v['targets'][n]))
    return result

def union_rows(all_rows):
    out={k:[]for k in ('pos','norm','uv','weights','indices')};out['targets']={n:[]for n in next(iter(all_rows.values()))['targets']}
    for r in all_rows.values():
        offset=len(out['pos']);out['indices'] += [x+offset for x in r['indices']]
        for k in ('pos','norm','uv','weights'):out[k]+=r[k]
        for n in out['targets']:out['targets'][n]+=r['targets'][n]
    return out

def aperture_edges(w):
    declared=w['apertures'];expect(set(declared)==set(APERTURES),'Explicit expected anatomical aperture topology required')
    pos=[tuple(v['position'])for v in w['vertices']];all_edges=set();counts={}
    for name,item in declared.items():
        expect(set(item)=={'topology','reason','vertex_cycle'} and item['topology']in ('closed','open') and isinstance(item['reason'],str) and 0<len(item['reason'])<=512,'Explicit aperture topology/reason required')
        ids=item['vertex_cycle']
        if item['topology']=='closed':expect(ids==[],'Closed aperture must not claim an open edge loop');counts[name]=0;continue
        es=cycle_edges(ids);expect(all(i<len(pos)for i in ids),'Aperture source index out of range')
        actual={edge(pos[a],pos[b])for a,b in es};expect(len(actual)==len(es) and not (actual&all_edges),'Overlapping aperture loops');all_edges|=actual;counts[name]=len(actual)
    return all_edges,counts

def verify_partition(rr,expected_apertures):
    h,n,b=(rr[k]for k in ROLE_NAMES);he,_=boundary(h);ne,_=boundary(n);be,_=boundary(b)
    hn=seam(h,n,'Head↔Neck');nb=seam(n,b,'Neck↔Body')
    expect(not(set(he)&set(be)) and set(ne)==(set(ne)&set(he))|(set(ne)&set(be)) and not(set(be)-set(ne)),'Unexpected direct Head/Body seam or unrelated open Neck/Body edge')
    expect(set(he)-set(ne)==expected_apertures,'Undeclared or missing anatomical aperture boundary')
    merged,_=boundary(union_rows(rr));expect(set(merged)==expected_apertures,'Continuous skin union boundary differs from authored aperture contract')
    return {'head_neck':hn,'neck_body':nb,'union_boundary_edges':len(merged),'orientation_and_manifold_connected':True}

def verify_source(w):
    expect(w.get('schema')==1 and w.get('kind')=='fate.connected_skin_source_witness.v1' and w.get('coordinate_space')=='gltf_y_up_x_z_minus_y' and w.get('source_mode') in ('actual_blender_connected_skin','synthetic_test_only') and not any(w.get(k)for k in ('native_bound','signed_runtime','visual_accepted')),'Explicit unsigned connected source witness required')
    expect(all(isinstance(w.get(k),str) and len(w[k])==64 and all(c in '0123456789abcdef' for c in w[k])for k in ('source_blend_sha256','mapping_sha256')) and all(isinstance(w.get(k),str)and w[k]for k in ('source_object','rig_object')),'Exact source and authoring mapping provenance required')
    rolemap=w['role_map'];expect(set(rolemap)==set(ROLE_NAMES) and all(set(v)=={'node','material'} and all(isinstance(x,str)and x for x in v.values()) for v in rolemap.values()),'Exact semantic material/node map required')
    expect(len({v['node']for v in rolemap.values()})==len({v['material']for v in rolemap.values()})==3,'Role nodes/materials must be distinct')
    bones=w['bone_names'];expect(isinstance(bones,list)and bones and len(bones)==len(set(bones))and all(isinstance(x,str)and x for x in bones),'Named source rig palette required')
    names=w['target_names'];expect(isinstance(names,list)and len(names)==len(set(names))and all(isinstance(x,str)and x for x in names),'Unique explicit source morph names required')
    vv=w['vertices'];tt=w['triangles'];expect(0<len(vv)<=100000 and 0<len(tt)<=200000,'Bounded connected skin source required')
    positions=[];used=set();bone_set=set(bones);target_set=set(names)
    for v in vv:
        expect(set(v)=={'position','weights','targets'} and finite(v['position'],3),'Malformed canonical source vertex');expect(all(struct.unpack('<f',struct.pack('<f',x))[0]==x for x in v['position']),'Source positions must be canonical float32 export space');positions.append(tuple(v['position']))
        ww=v['weights'];expect(isinstance(ww,dict)and 0<len(ww)<=4 and set(ww)<=bone_set and all(type(x)in(int,float)and math.isfinite(x)and 0<x<=1 for x in ww.values()) and abs(sum(ww.values())-1)<1e-5,'Invalid normalized named source weights')
        expect(set(v['targets'])==target_set and all(finite(x,3)for x in v['targets'].values()),'Missing/invalid source morph delta')
    # Source must actually be welded by vertex ID, not two touching shells
    # declared equivalent by a positional weld. Native export may split it.
    expect(len(set(positions))==len(positions),'Connected source has duplicate coincident vertex IDs; weld/review source explicitly')
    face_keys=set();by_role={k:{}for k in ROLE_NAMES}
    for t in tt:
        expect(set(t)=={'role','corners'}and t['role']in ROLE_NAMES and len(t['corners'])==3,'Malformed source triangle/role')
        ids=[]
        for c in t['corners']:
            expect(set(c)=={'vertex','uv','normal'}and type(c['vertex'])is int and 0<=c['vertex']<len(vv)and finite(c['uv'],2)and finite(c['normal'],3)and abs(sum(x*x for x in c['normal'])-1)<2e-4,'Invalid source triangle corner')
            ids.append(c['vertex']);used.add(c['vertex'])
        key=tuple(sorted(ids));expect(len(set(ids))==3 and key not in face_keys,'Duplicate or degenerate source triangle');face_keys.add(key)
        by_role[t['role']][cycle(ids)]=t['corners']
    expect(used==set(range(len(vv)))and all(by_role.values()),'Loose vertex or absent anatomical role')
    rr=role_rows(w,ROLE_NAMES);apertures,count=aperture_edges(w);source_partition=verify_partition(rr,apertures)
    return positions,by_role,apertures,count,source_partition

def verify(w,raw):
    positions,source,apertures,aperture_count,source_partition=verify_source(w);g=GLB(raw)
    skin=g.doc['skins'];expect(len(skin)==1,'Current native skin split requires one common skin palette')
    joint_names=[g.doc['nodes'][i]['name']for i in skin[0]['joints']];expect(len(joint_names)==len(set(joint_names))and set(joint_names)==set(w['bone_names']),'Actual export named skin palette differs from source rig')
    pos_to_id={p:i for i,p in enumerate(positions)};rr={};metrics={};target_names=set(w['target_names'])
    for role in ROLE_NAMES:
        desc=w['role_map'][role];ni,node,mesh,p=primitive(g,desc['node']);expect('material'in p and g.doc['materials'][p['material']]['name']==desc['material'] and sum(m.get('name')==desc['material']for m in g.doc['materials'])==1,'Canonical export material role mismatch')
        mi=node['mesh'];si=p['material'];expect(sum(n.get('name')==desc['node']for n in g.doc['nodes'])==1 and sum(n.get('mesh')==mi for n in g.doc['nodes'])==1 and sum(q.get('material')==si for m in g.doc['meshes']for q in m['primitives'])==1,'Role must have exactly one unique exported mesh/material primitive')
        r=rows(g,desc['node']);rr[role]=r;expect(set(r['targets'])<=target_names,'Unreviewed export morph target')
        seen=set();used=set();covered=set();maxuv=maxnorm=maxweight=maxdelta=0.
        for j in range(0,len(r['indices']),3):
            ids=r['indices'][j:j+3];expect(all(r['pos'][i]in pos_to_id for i in ids),'Actual exported position not exact canonical source row');source_ids=[pos_to_id[r['pos'][i]]for i in ids];key=cycle(source_ids);expect(key in source[role]and key not in seen,'Omitted/duplicated/reversed or wrong-role source triangle');seen.add(key);used.update(ids);covered.update(source_ids)
            corners={c['vertex']:c for c in source[role][key]}
            for i,vid in zip(ids,source_ids):
                c=corners[vid];v=w['vertices'][vid];expect(delta_close(r['uv'][i],c['uv'],UV_EPS),'Actual UV0 corner differs from source');expect(delta_close(r['norm'][i],c['normal'],SOURCE_NORMAL_EPS),'Actual exported NORMAL differs from source');expect(weights_close(r['weights'][i],v['weights']),'Actual exported named skin weight differs from source')
                maxuv=max(maxuv,max(abs(a-b)for a,b in zip(r['uv'][i],c['uv'])));maxnorm=max(maxnorm,max(abs(a-b)for a,b in zip(r['norm'][i],c['normal'])));maxweight=max(maxweight,max(abs(r['weights'][i].get(k,0)-v['weights'].get(k,0))for k in r['weights'][i].keys()|v['weights'].keys()))
                for name in target_names:
                    actual=r['targets'][name][i]if name in r['targets']else ZERO;source_delta=v['targets'][name];expect(delta_close(actual,source_delta,EPS_DELTA),'Actual exported source morph delta differs: '+name);maxdelta=max(maxdelta,max(abs(a-b)for a,b in zip(actual,source_delta)))
        expect(seen==set(source[role]) and used==set(range(len(r['pos']))),'Incomplete source triangle coverage or loose export vertex')
        # Require source target channels actually present if any nonzero row;
        # exact zero-only channels can be omitted by the current GLB exporter.
        expect(all(name in r['targets']or all(tuple(w['vertices'][i]['targets'][name])==ZERO for i in covered)for name in target_names),'Nonzero source target missing from exported role')
        metrics[role]={'node':desc['node'],'material':desc['material'],'source_vertices':len(covered),'export_vertices':len(used),'triangles':len(seen),'uv_split_extra_rows':len(used)-len(covered),'max_uv_component_error':maxuv,'max_normal_component_error':maxnorm,'max_named_weight_component_error':maxweight,'max_morph_delta_component_error':maxdelta}
    # Existing seam helpers compare exact exported normals, named joint rows and
    # every semantic delta across role boundaries, independent of source tolerances.
    # Merge role morph catalog with explicit zero rows only for union topology.
    for r in rr.values():
        for name in target_names:r['targets'].setdefault(name,[ZERO]*len(r['pos']))
    partition=verify_partition(rr,apertures)
    return {'schema':1,'kind':'unsigned_connected_skin_split_preflight','actual_glb_sha256':sha(raw),'source_mode':w['source_mode'],'source_vertex_count':len(positions),'source_triangles':len(w['triangles']),'aperture_boundary_edges':aperture_count,'source_partition':source_partition,'export_partition':partition,'role_corner_verification':metrics,'source_to_export_exact_positions_and_oriented_triangles':True,'source_skin_semantics_verified':True,'native_rest_bind_verified':False,'native_posed_contact_verified':False,'native_cook_verified':False,'signed_runtime':False,'visual_accepted':False}

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--witness',type=Path,required=True);p.add_argument('--witness-sha256',required=True);p.add_argument('--glb',type=Path,required=True);p.add_argument('--glb-sha256',required=True);a=p.parse_args()
    try:
        w=read(a.witness,128*1024*1024);g=read(a.glb,128*1024*1024);exact(w,a.witness_sha256);exact(g,a.glb_sha256);r=verify(document(w),g);r['source_witness_sha256']=a.witness_sha256;expect(read(a.witness,128*1024*1024)==w and read(a.glb,128*1024*1024)==g,'Input changed during verification');print(json.dumps(r,sort_keys=True,indent=2,allow_nan=False));return 0
    except (ValueError,KeyError,TypeError,IndexError,OSError,OverflowError,struct.error)as e:print('Connected skin split refused: '+str(e),file=sys.stderr);return 2
if __name__=='__main__':raise SystemExit(main())
