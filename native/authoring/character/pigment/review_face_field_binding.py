#!/usr/bin/env python3
"""Explicit two-step private Face material candidate. Never signs the original."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

import assemble_pigment_bundle as A
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from preflight_original_dcc_glb import GLB, array_item

need=A.need
sha=A.sha
read=A.read_regular
SLOT='Fate_Head_Skin'


def document(data):
    return json.loads(data,object_pairs_hook=A.unique_object,
                      parse_constant=lambda v:(_ for _ in ()).throw(ValueError('Nonfinite JSON value')))


def exact_file(path,digest,limit):
    need(A.digest(digest),'Exact approved SHA-256 required')
    raw=read(path,limit);need(sha(raw)==digest,'Approved input SHA-256 mismatch: '+path.name)
    return raw


def native(cli,*args):
    p=subprocess.run([str(cli),*map(str,args)],capture_output=True,text=True,check=False,timeout=180)
    need(p.returncode==0,'Native signed candidate gate: '+p.stderr.strip()[-4000:])
    return document(p.stdout)


def verify_uv(raw,receipt,group,node):
    r=receipt['uv0_correspondence']
    need(receipt['schema']==1 and receipt['glb_sha256']==sha(raw) and r['version']==1 and r['glb_sha256']==sha(raw)
         and receipt['preflight']['checks_pass'] is True and receipt['preflight']['asset_sha256']==sha(raw),
         'Bound GLB digest or geometry preflight mismatch')
    hits=[x for x in r['meshes'] if x['export_node']==node]
    need(len(hits)==1,'Expected one verified correspondence for exact source export node')
    match=hits[0];u=group['uv']
    need(match['status']=='verified' and match['source_object']==group['source_object'] and match['export_node']==node
         and match['material_role']==u['material_role']=='HeadSkin' and match['canonical_material']==SLOT
         and match['neutral_geometry_sha256']==u['reviewed_neutral_geometry_sha256']
         and match['uv_layer']==u['uv_layer'] and match['uv_topology_sha256']==u['uv_topology_sha256']
         and match['uv_stats']==u['uv_stats'] and match['uv_stats']['active_render_uv'] is True
         and A.digest(match['triangle_correspondence_sha256']),
         'Reviewed source role, exact neutral geometry or named UV fingerprint does not match binder')
    declared=[x for x in receipt['meshes'] if x['export_node']==node]
    need(len(declared)==1 and declared[0]['source_object']==group['source_object']
         and declared[0]['material_role']=='HeadSkin' and declared[0]['canonical_material']==SLOT,
         'Bound mesh role or source node inconsistent')
    # The independent binder has established actual source-corner to GLB-corner
    # identity across the Blender V flip and seam splits. Verify that its exact
    # exported stream still exists at the uniquely assigned canonical slot.
    g=GLB(raw);d=g.doc
    ni,mi,pi,si=(match[k] for k in ('glb_node_index','glb_mesh_index','glb_primitive_index','glb_material_index'))
    nd=array_item(d['nodes'],ni,'node');m=array_item(d['meshes'],mi,'mesh')
    p=array_item(m['primitives'],pi,'primitive');s=array_item(d['materials'],si,'material')
    need(nd['name']==node and nd['mesh']==mi and sum(x.get('name')==node for x in d['nodes'])==1 and
         sum(x.get('mesh')==mi for x in d['nodes'])==1 and len(m['primitives'])==1 and p['material']==si and
         s['name']==SLOT and sum(x.get('name')==SLOT for x in d['materials'])==1 and
         sum(q.get('material')==si for mesh in d['meshes'] for q in mesh['primitives'])==1 and
         p.get('mode',4)==4 and 'skin' in nd,'Face slot is shared, redirected or not the reviewed skinned primitive')
    a=p['attributes'];need('TEXCOORD_0' in a and all(not k.startswith('TEXCOORD_') or k=='TEXCOORD_0' for k in a),'Exact UV0 missing or ambiguous')
    nv,_,positions=g.accessor(a['POSITION'],'VEC3',(5126,));nu,_,uvs=g.accessor(a['TEXCOORD_0'],'VEC2',(5126,))
    ix,_,indices=g.accessor(p['indices'],'SCALAR',(5121,5123,5125))
    need(nv==nu==match['export_vertex_count'] and ix%3==0 and ix//3==match['source_triangle_count']==match['export_triangle_count']
         and ix==match['source_corner_count'] and 0<=match['split_source_vertex_count']<=u['uv_stats']['vertices'],
         'Verified correspondence counts disagree with actual UV0 stream')
    h=hashlib.sha256();h.update(struct.pack('>II',nv,ix))
    for pos,uv in zip(positions,uvs):
        need(all(math.isfinite(v) for v in (*pos,*uv)) and all(-1e-6<=v<=1.000001 for v in uv),'Invalid actual runtime UV0')
        h.update(struct.pack('>5f',*pos,*uv))
    for (i,) in indices:
        need(0<=i<nv,'Runtime Face index out of bounds');h.update(struct.pack('>I',i))
    need(h.hexdigest()==match['export_stream_sha256'],'Actual UV0 mesh stream is not the verified binder export')
    return match


def inspect(args):
    draft=args.draft;resources=args.resources;bound=args.bound
    for p in (draft,resources,bound):
        need(p.is_dir() and not p.is_symlink(),'Choose an ordinary input directory')
    need(args.project.is_file() and not args.project.is_symlink(),'Choose an ordinary saved source Project')
    groups=A.load_reviewed_bundle(draft,args.draft_sha256)
    # First deliverable intentionally accepts a complete, Face-only bundle.
    # Base/hair require a separately reviewed GLB image mutation; raw ink
    # requires a different protection contract. No implicit partial selection.
    expected,blobs=A.assemble(groups,args.draft_sha256)
    need(len(expected['resources'])==1 and expected['resources'][0]['resource_kind']=='face_field_rgba8'
         and not expected['blocked'] and not expected['incomplete'],
         'This stage accepts exactly one complete reviewed Face field; separate other map kinds')
    manifest_bytes=exact_file(resources/'material-resource-manifest.json',args.resource_sha256,1024*1024)
    need(document(manifest_bytes)==expected,'Assembled receipt is not exact deterministic reassembly of reviewed source pixels')
    need(set(p.name for p in resources.iterdir())=={'material-resource-manifest.json','resources'},'Unexpected resources directory contents')
    sub=resources/'resources';need(sub.is_dir() and not sub.is_symlink(),'Invalid resource path')
    item=expected['resources'][0];path=resources/item['path']
    need(set(p.name for p in sub.iterdir())=={path.name} and exact_file(path,item['sha256'],1024*1024)==blobs[item['path']],
         'Assembled field bytes do not match reviewed source masks')
    rec=exact_file(bound/'receipt.json',args.binder_sha256,4*1024*1024);receipt=document(rec)
    raw=exact_file(bound/'character.glb',receipt['glb_sha256'],64*1024*1024)
    node=item['export_node'];binding=verify_uv(raw,receipt,groups[node],node)
    project_review=native(args.native_cli,'review',args.project,sha(raw),SLOT,item['sha256'])
    need(project_review['asset_sha256']==sha(raw) and project_review['slot']==SLOT and
         project_review['new_field_sha256']==item['sha256'] and project_review['native_loader_verified'] is True,
         'Native review does not identify same verified asset and Face binding')
    summary={'version':1,'kind':'reviewed_artist_face_field_binding','draft_manifest_sha256':args.draft_sha256,
         'unsigned_resource_manifest_sha256':args.resource_sha256,'binder_receipt_sha256':args.binder_sha256,
         'bound_glb_sha256':sha(raw),'verified_source_uv0':binding,'resource':item,
         'native_review':project_review,'explicit_approval_required':True,'signed_runtime_materials':False,'visual_accepted':False}
    summary['approval_sha256']=sha(A.json_bytes(summary))
    return summary,path


def write_new(path,data):
    with path.open('xb') as f:f.write(data);f.flush();os.fsync(f.fileno())


def run(args):
    review,resource=inspect(args)
    if args.command=='review':
        need(args.review_file is not None,'Choose a new review receipt file')
        write_new(args.review_file,A.json_bytes(review));return review
    need(A.digest(args.approve_review_sha256),'Supply exact independently approved technical review digest')
    saved=document(read(args.review_file,4*1024*1024))
    need(saved==review and saved['approval_sha256']==args.approve_review_sha256,
         'Approval is missing or stale: source pixels, binder, resource, Project or closure changed')
    output=args.output.absolute()
    need(output.parent.is_dir() and not output.parent.is_symlink() and not output.exists() and not output.is_symlink(),
         'Choose fresh private candidate output')
    for root in (args.draft,args.resources,args.bound,args.project.parent):
        need(not output.resolve().is_relative_to(root.resolve()),'Candidate output must be outside reviewed inputs')
    # Native transaction writes only into privately owned staging. Final
    # publication waits for review revalidation and signed cold-load receipt.
    with TemporaryDirectory(prefix='.fate-face-pigment-',dir=output.parent) as folder:
        candidate=Path(folder)/'candidate'
        n=native(args.native_cli,'apply',args.project,review['bound_glb_sha256'],SLOT,review['resource']['sha256'],
                 resource,review['native_review']['review_sha256'],candidate)
        again,_=inspect(args);need(again==review,'Reviewed inputs changed during native candidate revision')
        need(n['asset_sha256']==review['bound_glb_sha256'] and n['resource_sha256']==review['resource']['sha256'] and
             n['native_review_sha256']==review['native_review']['review_sha256'] and n['signed_profile_revision_verified'] is True and
             n['native_loader_verified'] is True,'Native candidate receipt mismatch')
        done={'version':1,'kind':'signed_artist_face_field_candidate','approved_review_sha256':args.approve_review_sha256,
              'binder_receipt_sha256':args.binder_sha256,'source_draft_manifest_sha256':args.draft_sha256,
              'native_candidate':n,'uv0_verified':True,'signed_runtime_materials':True,
              'native_loader_verified':True,'visual_accepted':False,'native_cook_verified':False,'gpu_verified':False}
        write_new(candidate/'artist-face-field-binding-receipt.json',A.json_bytes(done))
        need(not output.exists() and not output.is_symlink(),'Candidate output appeared during staging')
        # Reserve the final directory atomically so never replace a raced
        # unrelated empty directory. The signed receipt is moved last.
        output.mkdir()
        moved=[]
        try:
            for src in sorted(candidate.iterdir(),key=lambda p:(p.name=='artist-face-field-binding-receipt.json',p.name)):
                dest=output/src.name;need(not dest.exists() and not dest.is_symlink(),'Unexpected candidate destination entry')
                src.rename(dest);moved.append(dest)
        except BaseException:
            for dest in reversed(moved):dest.rename(candidate/dest.name)
            try:output.rmdir()
            except OSError:pass
            raise
        return done


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('command',choices=('review','apply'))
    for name in ('draft','resources','bound','project','native-cli','review-file'):
        p.add_argument('--'+name,type=Path,required=True)
    for name in ('draft-sha256','resource-sha256','binder-sha256'):
        p.add_argument('--'+name,required=True)
    p.add_argument('--approve-review-sha256');p.add_argument('--output',type=Path)
    args=p.parse_args()
    try:
        need(args.command!='apply' or args.output is not None,'Apply requires explicit new output directory')
        print(json.dumps(run(args),indent=2,ensure_ascii=False));return 0
    except (OSError,ValueError,KeyError,TypeError,subprocess.SubprocessError) as e:
        print(str(e),file=sys.stderr);return 1

if __name__=='__main__':raise SystemExit(main())
