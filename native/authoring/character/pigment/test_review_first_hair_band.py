#!/usr/bin/env python3
"""Actual CPU synthetic skinned GLB/source corners and reviewed scalar bytes.
No Blender asset, native signing or renderer is used by these preflight tests.
"""
import copy,hashlib,json,struct,subprocess,sys,tempfile,unittest
from pathlib import Path
import assemble_pigment_bundle as A
import review_first_hair_band as R
from test_assemble_pigment_bundle import add,wire as png,write_manifest
from preflight_original_dcc_glb import GLB
from prove_original_dcc_uv0 import prove
NATIVE=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(NATIVE/'tests'))
from native_character_morph_import_test import wire

SLOT='Fate_Hair_Base'

def stage(root,nodes=1,different_masks=False,alpha='OPAQUE',semantic='Hair'):
    root.mkdir();(root/'maps').mkdir();old=(NATIVE/'fixtures/skinned_triangle.glb').read_bytes();g=GLB(old);d=copy.deepcopy(g.doc);b=bytearray(g.buf[:d['buffers'][0]['byteLength']]);names=['Fate_SyntheticHair_A','Fate_SyntheticHair_B'][:nodes]
    def view(raw):
        b.extend(bytes(-len(b)%4));i=len(d['bufferViews']);d['bufferViews'].append({'buffer':0,'byteOffset':len(b),'byteLength':len(raw)});b.extend(raw);return i
    # Explicit synthetic source positions and Blender-space UVs. Re-export
    # exact V flip as actual binary GLB UV0, then use existing prove() against
    # the independent source triangle witness (not a fabricated Blender asset).
    count,_,world=g.accessor(0,'VEC3',[5126]);assert count==3
    source_positions=[(x,-z,y)for x,y,z in world];uv=[(0.,1.),(1.,1.),(0.,0.)];runtime_uv=[(x,1-y)for x,y in uv]
    uv_accessor=len(d['accessors']);d['accessors'].append({'bufferView':view(struct.pack('<6f',*(x for row in runtime_uv for x in row))),'componentType':5126,'count':3,'type':'VEC2'})
    base=png(1,1,6,b'\x60\x40\x20\xff',srgb=True);d['images']=[{'name':'SyntheticBase','bufferView':view(base),'mimeType':'image/png'}];d['textures']=[{'source':0}]
    d['materials']=[{'name':SLOT,'alphaMode':alpha,'pbrMetallicRoughness':{'baseColorTexture':{'index':0}}}]
    prim=copy.deepcopy(d['meshes'][0]['primitives'][0]);prim['attributes']['TEXCOORD_0']=uv_accessor;prim['material']=0;d['meshes']=[{'primitives':[copy.deepcopy(prim)]}for _ in names];d['nodes'][0]['name']=names[0]
    if nodes==2:d['nodes'].append({'name':names[1],'mesh':1,'skin':0});d['scenes'][0]['nodes'].append(len(d['nodes'])-1)
    d['buffers'][0]['byteLength']=len(b);b.extend(bytes(-len(b)%4));raw=wire(d,b)
    prof=A.json_bytes({'version':1,'materials':{SLOT:{'semantic':semantic,'region':''}}})
    manifest={'version':1,'kind':'artist_pigment_draft_bundle','signed_runtime_materials':False,'runtime_accepted':False,'artist_attestation_scope':'Synthetic source witness review only','geometry_bridge_unchanged':True,'uv_contract':'Exact reviewed synthetic UV topology','semantic_contract':'Raw scalar test','maps':[]}
    source_records=[];snapshots=[]
    count,_,indices=g.accessor(4,'SCALAR',[5121,5123,5125]);assert count==3;inds=[x[0]for x in indices]
    # Canonical source hash includes original source corner indices and UVs.
    uh=hashlib.sha256(struct.pack('>III',3,3,1))
    for i in inds:uh.update(struct.pack('>Iff',i,*uv[i]))
    uh.update(struct.pack('>III',0,3,0));geo=A.sha(struct.pack('>I',3)+b''.join(struct.pack('>fff',*x)for x in source_positions))
    layer={'uv_layer':'ArtistUV','uv_topology_sha256':uh.hexdigest(),'uv_stats':{'vertices':3,'loops':3,'polygons':1,'uv_min':[0.,0.],'uv_max':[1.,1.],'uv_layer_index':0,'active_render_uv':True},'coords':[uv[i]for i in inds]}
    for i,name in enumerate(names):
        rgba=bytes((x*5+y*3+(i if different_masks else 0))%256 for y in range(64)for x in range(64));add(root,manifest,name,'HairBase','hair_band_draft',rgba)
        record=manifest['maps'][-1];record.update(uv_layer=layer['uv_layer'],uv_topology_sha256=layer['uv_topology_sha256'],uv_stats=layer['uv_stats'],reviewed_neutral_geometry_sha256=geo)
        source_records.append({'source_object':record['source_object'],'export_node':name,'material_role':'HairBase','canonical_material':SLOT})
        snapshots.append(({'has_uv':True,'neutral_geometry_sha256':geo,'layers':[layer]}, {'positions':source_positions,'loops':inds,'triangles':[tuple(range(3))]}))
    draft_sha=write_manifest(root,manifest);groups=A.load_reviewed_bundle(root,draft_sha)
    proof=prove(raw,source_records,snapshots);assert all(x['status']=='verified'for x in proof['meshes'])
    receipt={'schema':1,'glb_sha256':A.sha(raw),'source_sha256':A.sha(A.json_bytes(source_positions)),'mapping_sha256':A.sha(A.json_bytes(source_records)),'rig_rest_preserved':True,'preflight':{'checks_pass':True,'asset_sha256':A.sha(raw)},'meshes':source_records,'uv0_correspondence':proof}
    binder_sha=A.sha(A.json_bytes(receipt));return raw,prof,groups,receipt,draft_sha,binder_sha

def pre(st,policy='independent',approve=None):
    raw,prof,groups,receipt,draft_sha,binder_sha=st;return R.preflight(raw,prof,SLOT,policy,groups,receipt,draft_sha,binder_sha,approve)

class FirstHair(unittest.TestCase):
    def test_unique_owner_and_exact_negative_inputs(self):
        with tempfile.TemporaryDirectory()as tmp:
            st=stage(Path(tmp)/'single');self.assertTrue(pre(st)['technical_preflight_pass'])
            for k,v in [('status','unverified'),('uv_topology_sha256','0'*64),('export_stream_sha256','0'*64),('glb_material_index',99)]:
                bad=list(copy.deepcopy(st));bad[3]['uv0_correspondence']['meshes'][0][k]=v
                with self.assertRaises(ValueError):pre(bad)
            bad=list(copy.deepcopy(st));bad[3]['glb_sha256']='0'*64
            with self.assertRaises(ValueError):pre(bad)
            bad=list(copy.deepcopy(st));bad[2]={}
            with self.assertRaises(ValueError):pre(bad)
            dr=Path(tmp)/'single';m=json.loads((dr/'pigment-manifest.json').read_bytes());p=dr/m['maps'][0]['path'];p.write_bytes(p.read_bytes()+b'!')
            with self.assertRaises(ValueError):A.load_reviewed_bundle(dr,st[4])
    def test_shared_overlap_explicit_common_mask(self):
        with tempfile.TemporaryDirectory()as tmp:
            st=stage(Path(tmp)/'shared',2);shared=pre(st);self.assertFalse(shared['technical_preflight_pass']);self.assertEqual(shared['pair_sampled_overlap'][0]['fraction_smaller'],1.)
            review=pre(st,'common-mask');self.assertFalse(review['technical_preflight_pass']);self.assertIn('common_mask_review_sha256',review)
            self.assertFalse(pre(st,'common-mask','0'*64)['technical_preflight_pass']);self.assertTrue(pre(st,'common-mask',review['common_mask_review_sha256'])['technical_preflight_pass'])
            bad=list(copy.deepcopy(st));bad[2].pop(next(iter(bad[2])))
            with self.assertRaises(ValueError):pre(bad,'common-mask',review['common_mask_review_sha256'])
            other=stage(Path(tmp)/'different',2,True)
            with self.assertRaises(ValueError):pre(other,'common-mask')
    def test_cli_exact_hashes_and_read_only(self):
        with tempfile.TemporaryDirectory()as tmp:
            root=Path(tmp);draft=root/'draft';raw,prof,groups,receipt,draft_sha,binder_sha=stage(draft)
            glb=root/'actor.glb';profile=root/'material.json';binder=root/'receipt.json';glb.write_bytes(raw);profile.write_bytes(prof);binder.write_bytes(A.json_bytes(receipt))
            def inventory():return {p.relative_to(root).as_posix():A.sha(p.read_bytes())for p in root.rglob('*')if p.is_file()}
            before=inventory();cmd=[sys.executable,'-B',str(Path(R.__file__)),'--glb',str(glb),'--glb-sha256',A.sha(raw),'--profile',str(profile),'--profile-sha256',A.sha(prof),'--slot',SLOT,'--draft',str(draft),'--draft-sha256',draft_sha,'--binder',str(binder),'--binder-sha256',binder_sha]
            x=subprocess.run(cmd,capture_output=True,text=True,timeout=10);self.assertEqual(x.returncode,0,x.stderr);self.assertTrue(json.loads(x.stdout)['technical_preflight_pass']);self.assertEqual(inventory(),before)
            for flag in ('--glb-sha256','--profile-sha256','--draft-sha256','--binder-sha256'):
                altered=cmd.copy();altered[altered.index(flag)+1]='0'*64;x=subprocess.run(altered,capture_output=True,text=True,timeout=10);self.assertEqual(x.returncode,2,x.stderr);self.assertEqual(inventory(),before)

    def test_opaque_eye_refused(self):
        with tempfile.TemporaryDirectory()as tmp:
            st=stage(Path(tmp)/'eye',semantic='Eye');out=pre(st);self.assertFalse(out['eye_catchlight_eligible']);self.assertFalse(out['technical_preflight_pass'])

if __name__=='__main__':unittest.main(verbosity=2)
