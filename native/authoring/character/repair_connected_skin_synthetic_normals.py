"""Synthetic fixture-only diagnostic source CORNER NORMAL preservation.
This is NOT a generic artist asset writer, importer, signing or Cook path.
"""
import copy,json,struct,sys
from pathlib import Path
from collections import defaultdict
import verify_connected_skin_split as V
from preflight_original_dcc_glb import GLB,expect
from preflight_original_sewn_skin import rows
from migrate_original_full_head_expressions import primitive
from test_connected_skin_split import ROLES,wire

def repair(w,raw):
    expect(w['source_mode']=='actual_blender_connected_skin' and w['source_object']=='SyntheticConnectedSkin' and w['rig_object']=='SyntheticRig' and w['role_map']==ROLES,'Synthetic actual Blender test fixture only')
    try:V.verify(w,raw)
    except ValueError as e:expect('NORMAL differs from source' in str(e),'Expected known original custom-normal representation rejection')
    else:raise ValueError('Expected original real Blender split to be rejected; no implicit repair')
    source_positions,source_tris,*_=V.verify_source(w);by_pos={p:i for i,p in enumerate(source_positions)};old=GLB(raw);d=copy.deepcopy(old.doc);binary=bytearray(old.buf);normal_links={};counts={}
    for role in V.ROLE_NAMES:
        desc=w['role_map'][role];r=rows(old,desc['node']);desired=defaultdict(set)
        for j in range(0,len(r['indices']),3):
            ids=r['indices'][j:j+3];expect(all(r['pos'][i]in by_pos for i in ids),'Exact source position mapping required');iv=[by_pos[r['pos'][i]]for i in ids];cs={c['vertex']:c for c in source_tris[role][V.cycle(iv)]}
            for i,v in zip(ids,iv):desired[i].add(tuple(cs[v]['normal']))
        expect(set(desired)==set(range(len(r['pos'])))and all(len(q)==1 for q in desired.values()),'Ambiguous or incomplete authored normal ownership; explicit topology split needed')
        normal_values=[next(iter(desired[i]))for i in range(len(desired))];binary.extend(bytes(-len(binary)%4));view=len(d['bufferViews']);payload=b''.join(struct.pack('<3f',*n)for n in normal_values);d['bufferViews'].append({'buffer':0,'byteOffset':len(binary),'byteLength':len(payload),'target':34962});binary.extend(payload);accessor=len(d['accessors']);d['accessors'].append({'bufferView':view,'componentType':5126,'count':len(normal_values),'type':'VEC3'})
        _,node,_,p=primitive(old,desc['node']);mi=node['mesh'];old_index=p['attributes']['NORMAL'];d['meshes'][mi]['primitives'][0]['attributes']['NORMAL']=accessor;normal_links[mi]=old_index;counts[role]=len(normal_values)
    d['buffers'][0]['byteLength']=len(binary);binary.extend(bytes(-len(binary)%4));candidate=wire(d,binary);new=GLB(candidate)
    # Independent append-only check, reverse only three allowed NORMAL links
    # and appended accessor/view rows; all original JSON + bytes exactly retained.
    restored=copy.deepcopy(new.doc)
    for mi,index in normal_links.items():restored['meshes'][mi]['primitives'][0]['attributes']['NORMAL']=index
    restored['accessors']=restored['accessors'][:len(old.doc['accessors'])];restored['bufferViews']=restored['bufferViews'][:len(old.doc['bufferViews'])];restored['buffers'][0]['byteLength']=old.doc['buffers'][0]['byteLength']
    expect(restored==old.doc and new.buf[:len(old.buf)]==old.buf,'Unexpected non-NORMAL GLB mutation')
    proof=V.verify(w,candidate);return candidate,{'schema':1,'kind':'synthetic_blender_connected_skin_normal_stream_preservation','old_glb_sha256':V.sha(raw),'candidate_glb_sha256':V.sha(candidate),'appended_normal_rows':counts,'old_glb_json_and_binary_prefix_exact':True,'verified_preflight':proof,'signed_runtime':False,'visual_accepted':False}

def main():
    src,src_sha,glb,glb_sha,out=sys.argv[1:];src,glb,out=map(Path,(src,glb,out));wbytes=V.read(src,128*1024*1024);raw=V.read(glb,128*1024*1024);V.exact(wbytes,src_sha);V.exact(raw,glb_sha);expect(not out.exists()and not out.is_symlink(),'Fresh synthetic output required');candidate,proof=repair(V.document(wbytes),raw);proof['witness_sha256']=src_sha;expect(V.read(src,128*1024*1024)==wbytes and V.read(glb,128*1024*1024)==raw,'Source changed');
    with out.open('xb')as f:f.write(candidate)
    print(json.dumps(proof,indent=2,sort_keys=True,allow_nan=False))
if __name__=='__main__':main()
