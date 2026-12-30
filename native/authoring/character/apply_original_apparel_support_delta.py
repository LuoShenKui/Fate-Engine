#!/usr/bin/env python3
"""Apply only the verified B05 seven-accessory stream delta to an
independently bound, compatible v3 original GLB. No signing/Cook/art approval.
"""
import argparse,copy,hashlib,json,struct,tempfile,shutil
from collections import Counter
from pathlib import Path
from preflight_original_dcc_glb import GLB,report

ORIGINAL='06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76'
PIECES={*(f'Fate_Original_Collar_{s}' for s in (-1,1)),*(f'Fate_Original_Bow_{s}' for s in (-1,1)),
        *(f'Fate_Original_Bow_Tail_{s}' for s in (-1,1)),'Fate_Original_Bow_Knot'}

def need(ok,why):
    if not ok:raise ValueError(why)
def sha(raw):return hashlib.sha256(raw).hexdigest()
def read(p,limit=64*1024*1024):
    need(p.is_file() and not p.is_symlink() and 0<p.stat().st_size<=limit,'Require bounded ordinary input: '+p.name)
    return p.read_bytes()
def unique(pairs):
    d={}
    for k,v in pairs:
        need(k not in d,'Duplicate JSON key');d[k]=v
    return d
def exact(p,digest,limit=64*1024*1024):
    raw=read(p,limit);need(isinstance(digest,str) and len(digest)==64 and sha(raw)==digest,'Approved SHA mismatch: '+p.name)
    return raw
def js(raw):return json.loads(raw,object_pairs_hook=unique)
def access(g,i):
    a=g.doc['accessors'][i];n,c,rows=g.accessor(i,a['type'],[a['componentType']],morph='sparse' in a)
    return n,c,list(rows)
def nodes(g):
    d={n['name']:n for n in g.doc['nodes']};need(len(d)==len(g.doc['nodes']),'Unique source node names required');return d
def primitive(g,name):
    n=nodes(g)[name];m=g.doc['meshes'][n['mesh']]
    need(len(m['primitives'])==1 and n.get('skin') is not None,'One skinned primitive required: '+name)
    need(sum(x.get('mesh')==n['mesh'] for x in g.doc['nodes'])==1,'Accessory mesh is shared: '+name)
    p=m['primitives'][0]
    need(p.get('mode',4)==4 and not p.get('targets') and set(p['attributes'])=={'POSITION','NORMAL','JOINTS_0','WEIGHTS_0'},
         'Unsupported accessory triangle/morph/UV schema: '+name)
    need(g.doc['materials'][p['material']]['name']==name,'Exact canonical accessory material mismatch')
    return n,p
def data(g,p):
    return {k:access(g,i) for k,i in p['attributes'].items()},access(g,p['indices'])
def projected(g,p):
    coords=access(g,p['attributes']['POSITION'])[2];indices=[x[0] for x in access(g,p['indices'])[2]]
    need(len(indices)%3==0,'Expected original triangle stream')
    def key(q):
        xy=[tuple(coords[i][:2]) for i in q]
        return min(tuple(xy[k:]+xy[:k]) for k in range(3))
    return Counter(key(indices[i:i+3]) for i in range(0,len(indices),3))
def palette(g,n):
    s=g.doc['skins'][n['skin']]
    return [g.doc['nodes'][i]['name'] for i in s['joints']],access(g,s['inverseBindMatrices'])
def wire(doc,raw):
    doc['buffers'][0]['byteLength']=len(raw)
    body=json.dumps(doc,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode()
    body+=b' '*(-len(body)%4);raw+=b'\0'*(-len(raw)%4)
    return struct.pack('<4s4I',b'glTF',2,28+len(body)+len(raw),len(body),0x4e4f534a)+body+struct.pack('<2I',len(raw),0x004e4942)+raw

def run(args):
    for root in (args.corrected,args.bound):
        need(root.is_dir() and not root.is_symlink(),'Choose regular reviewed input')
    base_raw=exact(args.original,ORIGINAL);base=GLB(base_raw)
    sr_raw=exact(args.corrected/'support-fit-receipt.json',args.support_receipt_sha256,2*1024*1024);sr=js(sr_raw)
    corr_raw=exact(args.corrected/'candidate.glb',sr['candidate_glb_sha256']);corr=GLB(corr_raw)
    need(sr['kind']=='original_B05_apparel_support_candidate' and sr['source_glb_sha256']==ORIGINAL and len(sr['cases'])==54 and
         set(sr['export']['changed_meshes'])==PIECES and sr['export']['rig_skin_material_texture_image_exact'] is True and
         sr['export']['all_other_mesh_streams_exact'] is True and sr['export']['projected_accessory_triangle_corners_exact'] is True and
         all(set(r['pieces'])==PIECES and not r['inter_piece_overlaps'] and all(not v['penetrating_samples'] and not v['support_overlaps'] and
             .2<=v['min_gap_mm']<=v['max_gap_mm']<=12 for v in r['pieces'].values()) for r in sr['cases']),
         'Original support-fit receipt is not a passing seven-piece candidate')
    br_raw=exact(args.bound/'receipt.json',args.bound_receipt_sha256,4*1024*1024);br=js(br_raw)
    target_raw=exact(args.bound/'character.glb',br['glb_sha256']);target=GLB(target_raw)
    ext=target.doc.get('extensions',{}).get('FATE_npr_expression')
    need(br['rig_rest_preserved'] is True and br['preflight']['checks_pass'] is True and br['preflight']['asset_sha256']==sha(target_raw) and
         ext and ext['version']==3 and 'blink' in ext['expressions'] and 'smile' in ext['expressions'],
         'Exact prior verified v3 original expression binding required')
    need(report(base_raw)['checks_pass'] and report(corr_raw)['checks_pass'] and report(target_raw)['checks_pass'],'Prior original GLB preflight failed')
    # Start from exact target JSON and exact target declared BIN prefix. Only
    # append corrected accessors/views, no rewrites of any existing buffer.
    doc=copy.deepcopy(target.doc);raw=bytearray(target.buf[:target.length]);view_map={};access_map={};original_refs={}
    def append_accessor(index):
        if index in access_map:return access_map[index]
        a=copy.deepcopy(corr.doc['accessors'][index]);need('sparse' not in a and 'bufferView' in a,'Sparse accessory delta refused')
        old=a['bufferView']
        if old not in view_map:
            v,offset,size=corr.view(old);nv=copy.deepcopy(v);raw.extend(bytes(-len(raw)%4))
            nv['byteOffset']=len(raw);raw.extend(corr.buf[offset:offset+size])
            view_map[old]=len(doc['bufferViews']);doc['bufferViews'].append(nv)
        a['bufferView']=view_map[old];access_map[index]=len(doc['accessors']);doc['accessors'].append(a)
        return access_map[index]
    for name in sorted(PIECES):
        on,op=primitive(base,name);cn,cp=primitive(corr,name);tn,tp=primitive(target,name)
        need(palette(base,on)==palette(corr,cn)==palette(target,tn),'Incompatible exact accessory skin palette/inverse binds: '+name)
        need(data(base,op)==data(target,tp),'Independent target differs from original accessory source streams: '+name)
        need(data(base,op)!=data(corr,cp) and projected(base,op)==projected(corr,cp),
             'Corrected accessory missing or changed original projected triangle design: '+name)
        slot=doc['meshes'][tn['mesh']]['primitives'][0];original_refs[name]=copy.deepcopy(slot)
        slot['attributes']={k:append_accessor(i) for k,i in cp['attributes'].items()}
        slot['indices']=append_accessor(cp['indices'])
    candidate=wire(doc,raw);g=GLB(candidate)
    need(bytes(g.buf[:target.length])==bytes(target.buf[:target.length]),'Original target binary streams modified')
    restored=copy.deepcopy(g.doc);restored['bufferViews']=restored['bufferViews'][:len(target.doc['bufferViews'])]
    restored['accessors']=restored['accessors'][:len(target.doc['accessors'])]
    restored['buffers'][0]['byteLength']=target.length
    for name,p in original_refs.items():
        n,q=primitive(g,name);_,cp=primitive(corr,name)
        need(data(g,q)==data(corr,cp),'Corrected accessory payload mismatch after append: '+name)
        restored['meshes'][n['mesh']]['primitives'][0]=p
    need(restored==target.doc,'Unrelated target metadata or existing accessors modified')
    preflight=report(candidate);need(preflight['checks_pass'],'Actual candidate native GLB preflight failed')
    need(g.doc['extensions']['FATE_npr_expression']==ext,'Original v3 authored expression binding changed')
    # No source UV receipt is re-issued: the prior exact head/UV stream is
    # preserved, but this is an unsigned new GLB revision after the binder.
    result={'schema':1,'kind':'unsigned_original_B05_apparel_delta_on_verified_v3','glb_sha256':sha(candidate),
        'rig_rest_preserved':True,'preflight':preflight,'source_glb_sha256':sha(target_raw),
        'source_binder_receipt_sha256':args.bound_receipt_sha256,'support_fit_receipt_sha256':args.support_receipt_sha256,
        'corrected_support_glb_sha256':sha(corr_raw),'modified_accessory_nodes':sorted(PIECES),'existing_binary_prefix_exact':True,
        'all_other_GLTF_metadata_and_accessors_exact':True,'rig_inverse_binds_exact':True,'projected_accessory_triangle_corners_exact':True,'authored_v3_expression_exact':True,
        'signed_project':False,'native_loader_verified':False,'native_cook_verified':False,'visual_accepted':False}
    out=args.output.absolute()
    need(not out.exists() and not out.is_symlink() and out.parent.is_dir() and not any(out.resolve().is_relative_to(x.resolve())
        for x in (args.corrected,args.bound,args.original.parent)),'Choose isolated fresh output')
    stage=Path(tempfile.mkdtemp(prefix='.fate-apparel-v3-',dir=out.parent))
    try:
        (stage/'character.glb').write_bytes(candidate);(stage/'receipt.json').write_text(json.dumps(result,indent=2)+'\n')
        need(not out.exists() and not out.is_symlink(),'Output already exists')
        stage.rename(out)
    finally:
        if stage.exists():shutil.rmtree(stage)
    return result

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('original','corrected','bound','output'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--support-receipt-sha256',required=True);p.add_argument('--bound-receipt-sha256',required=True)
    try:print(json.dumps(run(p.parse_args()),indent=2))
    except (ValueError,KeyError,OSError) as e:p.exit(1,str(e)+'\n')
