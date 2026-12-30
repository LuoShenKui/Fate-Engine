#!/usr/bin/env python3
"""Independent synthetic maps/negative controls for the reviewed pigment assembler."""
import copy
import hashlib
import json
import math
from pathlib import Path
import random
import shutil
import struct
from tempfile import TemporaryDirectory
import unittest
import zlib
import assemble_pigment_bundle as a

SHA=lambda b:hashlib.sha256(b).hexdigest()
SIZE=64
FACE_NODE='Fate_TestFace';HAIR_NODE='Fate_TestHair'


def wire(w,h,kind,pixels,srgb=False,extra=b''):
    def chunk(tag,buf):return struct.pack('>I',len(buf))+tag+buf+struct.pack('>I',zlib.crc32(tag+buf)&0xffffffff)
    stride=w*(4 if kind==6 else 1)
    raw=b''.join(b'\0'+pixels[i:i+stride] for i in range(0,len(pixels),stride))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,kind,0,0,0))+(chunk(b'sRGB',b'\0') if srgb else b'')+extra+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')


def independent_decode(raw):
    i=8;tags=[];data=b''
    while i<len(raw):
        n=int.from_bytes(raw[i:i+4],'big');tag=raw[i+4:i+8];buf=raw[i+8:i+8+n]
        assert zlib.crc32(tag+buf)&0xffffffff==int.from_bytes(raw[i+8+n:i+12+n],'big')
        tags.append(tag);i+=12+n
        if tag==b'IHDR':w,h,depth,kind,comp,flt,interlace=struct.unpack('>IIBBBBB',buf)
        if tag==b'IDAT':data+=buf
    assert i==len(raw) and depth==8 and kind in (0,6) and not any((comp,flt,interlace))
    pixels=zlib.decompress(data);stride=w*(4 if kind==6 else 1)+1
    assert len(pixels)==stride*h and all(pixels[i]==0 for i in range(0,len(pixels),stride))
    return w,h,kind,tags,b''.join(pixels[i+1:i+stride] for i in range(0,len(pixels),stride))


def pixel_sha(w,h,kind,pixels):
    rgba=pixels if kind==6 else b''.join(bytes((v,v,v,255)) for v in pixels)
    return SHA(struct.pack('>II',w,h)+rgba)


def write_manifest(root,m):
    p=root/'pigment-manifest.json';p.write_text(json.dumps(m,indent=2)+'\n');return SHA(p.read_bytes())


def add(root,m,node,role,semantic,pixels,w=SIZE,h=SIZE,extra=b''):
    kind=6 if semantic=='base_color' else 0;path=f'maps/{node}__{semantic}.png'
    raw=wire(w,h,kind,pixels,kind==6,extra);(root/path).write_bytes(raw)
    ph=pixel_sha(w,h,kind,pixels)
    record={'source_object':node+'_source','export_node':node,'material_role':role,'uv_layer':'ArtistUV',
            'uv_topology_sha256':SHA((node+'uv').encode()),'uv_stats':{'vertices':4,'loops':4,'polygons':1,'uv_min':[0.,0.],
                'uv_max':[1.,1.],'uv_layer_index':0,'active_render_uv':True},
            'reviewed_neutral_geometry_sha256':SHA((node+'geo').encode()),'map_semantic':semantic,
            'colorspace':'sRGB' if kind==6 else 'linear','channels':'RGBA8' if kind==6 else 'scalar Gray8 opaque',
            'width':w,'height':h,'path':path,'sha256':SHA(raw),'reviewed_rgba_pixel_sha256':ph,
            'origin':'artist_declared_original_local_png','origin_file_sha256':SHA(raw),'origin_rgba_pixel_sha256':ph,
            'artist_label':'Synthetic QA Artist','origin_note':'Original synthetic test map','created_utc':'2026-12-30T18:00:00+00:00',
            'review_note':'Explicit synthetic QA review','reviewed_utc':'2026-12-30T18:01:00+00:00'}
    m['maps'].append(record);return record


def create_fixture(root):
    root.mkdir();(root/'maps').mkdir()
    m={'version':1,'kind':'artist_pigment_draft_bundle','signed_runtime_materials':False,'runtime_accepted':False,
       'artist_attestation_scope':'Synthetic explicit reviewed test','geometry_bridge_unchanged':True,
       'uv_contract':'Exact reviewed source UV topology','semantic_contract':'Raw scalar test maps','maps':[]}
    face_channels=[bytes((x*3+y*7+offset)%256 for y in range(SIZE) for x in range(SIZE)) for offset in (13,89,177)]
    for semantic,pixels in zip(a.FACE,face_channels):add(root,m,FACE_NODE,'HeadSkin',semantic,pixels)
    base=bytes(v for y in range(SIZE) for x in range(SIZE) for v in (x*4,y*4,42,255))
    add(root,m,FACE_NODE,'HeadSkin','base_color',base)
    hair=bytes((x*8+y*3)%256 for y in range(SIZE) for x in range(SIZE));add(root,m,HAIR_NODE,'HairBase','hair_band_draft',hair)
    seeds={(7,11),(22,44),(49,50)}
    ink=bytes(255 if (x,y) in seeds else 30 for y in range(SIZE) for x in range(SIZE));add(root,m,HAIR_NODE,'HairBase','surface_ink_draft',ink)
    write_manifest(root,m)
    return m,face_channels,base,hair,seeds


class TestAssembler(unittest.TestCase):
    def setUp(self):
        self.tmp=TemporaryDirectory();self.root=Path(self.tmp.name);self.source=self.root/'draft';self.output=self.root/'ready'
        self.m,self.face,self.base,self.hair,self.seeds=create_fixture(self.source)
    def tearDown(self):self.tmp.cleanup()
    def digest(self):return write_manifest(self.source,self.m)
    def run_valid(self,dest=None):
        return a.run(self.source,dest or self.output,self.digest(),ink_centerline=True,ink_threshold=128,ink_max_distance=16)
    def refuse(self,part=None,**kw):
        args={'ink_centerline':True,'ink_threshold':128,'ink_max_distance':16};args.update(kw)
        with self.assertRaisesRegex((ValueError,OSError),part or '.+'):
            a.run(self.source,self.output,self.digest(),**args)
        self.assertFalse(self.output.exists())
    def record(self,semantic):return next(x for x in self.m['maps'] if x['map_semantic']==semantic)
    def test_complete_resources_and_determinism(self):
        receipt=self.run_valid();self.assertFalse(receipt['runtime_accepted']);self.assertFalse(receipt['signed_runtime_materials']);self.assertFalse(receipt['uv0_verified'])
        self.assertFalse(receipt['incomplete']);self.assertEqual(len(receipt['resources']),4)
        for r in receipt['resources']:
            data=(self.output/r['path']).read_bytes();self.assertEqual(SHA(data),r['sha256'])
            w,h,kind,tags,p=independent_decode(data);self.assertEqual((w,h),(SIZE,SIZE))
            if r['resource_kind']=='face_field_rgba8':
                self.assertEqual((kind,tags),(6,[b'IHDR',b'IDAT',b'IEND']))
                for c,src in enumerate(self.face):self.assertEqual(p[c::4],src)
                self.assertEqual(p[3::4],bytes([255])*(SIZE*SIZE))
            elif r['resource_kind']=='base_color':
                self.assertEqual(p,self.base);self.assertEqual(data,(self.source/self.record('base_color')['path']).read_bytes())
            elif r['resource_kind']=='hair_band_gray8':
                self.assertEqual(p,self.hair);self.assertEqual(data,(self.source/self.record('hair_band_draft')['path']).read_bytes())
            else:
                self.assertEqual(kind,0);self.assertEqual(tags,[b'IHDR',b'IDAT',b'IEND']);self.assertEqual(r['distance_encoding']['seed_count'],3)
                oracle=bytes(min(255,math.floor(math.sqrt(min((x-u)**2+(y-v)**2 for u,v in self.seeds))*255/16+.5)) for y in range(SIZE) for x in range(SIZE))
                self.assertEqual(p,oracle)
                self.assertFalse(r['distance_encoding']['signed_distance'])
            self.assertTrue(r['uv_topology_sha256']);self.assertTrue(r['reviewed_neutral_geometry_sha256']);self.assertTrue(r['source_reviewed_maps'])
        other=self.root/'other';self.run_valid(other)
        self.assertEqual({p.relative_to(self.output):p.read_bytes() for p in self.output.rglob('*') if p.is_file()},
                         {p.relative_to(other):p.read_bytes() for p in other.rglob('*') if p.is_file()})
    def test_exact_edt_against_brute_force(self):
        rng=random.Random(19)
        for n in range(2,55):
            f=[None if rng.random()<.2 else rng.randrange(20) for _ in range(n)]
            if all(v is None for v in f):continue
            self.assertEqual(a.edt_line(f),[min(v+(q-i)**2 for i,v in enumerate(f) if v is not None) for q in range(n)])
    def test_wrong_manifest_digest(self):
        with self.assertRaisesRegex(ValueError,'manifest SHA'):
            a.run(self.source,self.output,'0'*64)
        self.assertFalse(self.output.exists())
    def test_tampered_file_and_reviewed_pixels(self):
        r=self.record('hair_band_draft');p=self.source/r['path'];p.write_bytes(wire(SIZE,SIZE,0,bytes([42])*(SIZE*SIZE)))
        self.refuse('file SHA');r['sha256']=SHA(p.read_bytes());self.refuse('decoded map pixels')
    def test_metadata_and_crc(self):
        r=self.record('hair_band_draft');p=self.source/r['path'];data=wire(SIZE,SIZE,0,self.hair,extra=a.chunk(b'tEXt',b'bad\x00metadata'));p.write_bytes(data);r['sha256']=SHA(data);self.refuse('not clean')
        data=bytearray(wire(SIZE,SIZE,0,self.hair));data[43]^=1;p.write_bytes(data);r['sha256']=SHA(data);self.refuse('CRC')
    def test_review_group_drift(self):
        r=self.record('face_protection_draft');old=r['uv_topology_sha256'];r['uv_topology_sha256']='a'*64;self.refuse('disagree');r['uv_topology_sha256']=old
        old=r['reviewed_neutral_geometry_sha256'];r['reviewed_neutral_geometry_sha256']='b'*64;self.refuse('disagree');r['reviewed_neutral_geometry_sha256']=old
        r['uv_stats']['uv_max']=[2,1];self.refuse('UV values')
    def test_role_path_duplicates_and_extra_files(self):
        r=self.record('face_threshold_draft');r['material_role']='HairBase';self.refuse('material role');r['material_role']='HeadSkin'
        old=r['path'];r['path']='maps/../private.png';self.refuse('map path');r['path']=old
        self.m['maps'].append(copy.deepcopy(r));self.refuse('duplicate');self.m['maps'].pop()
        (self.source/'maps/private.png').write_bytes(b'not reviewed');self.refuse('Unrelated map')
    def test_symlink_refused(self):
        r=self.record('hair_band_draft');p=self.source/r['path'];other=self.root/'source.png';p.rename(other);p.symlink_to(other)
        self.refuse('bounded regular')
    def test_duplicate_json_and_flags(self):
        p=self.source/'pigment-manifest.json';text=p.read_text().replace('"version": 1','"version": 1, "version": 1',1);p.write_text(text)
        with self.assertRaisesRegex(ValueError,'Duplicate JSON key'):a.run(self.source,self.output,SHA(p.read_bytes()))
        self.m['runtime_accepted']=True;self.refuse('unsigned reviewed');self.m['runtime_accepted']=False
        self.m['maps'][0]['review_note']='';self.refuse('review_note')
    def test_missing_face_and_protected_ink(self):
        r=self.record('face_protection_draft');self.m['maps'].remove(r);(self.source/r['path']).unlink()
        self.refuse('Incomplete face channels')
        receipt=a.run(self.source,self.output,self.digest(),allow_incomplete=True)
        self.assertTrue(receipt['incomplete']);self.assertTrue(any('Incomplete face' in row['reason'] for row in receipt['blocked']))
        self.assertTrue(any('centerline-seed' in row['reason'] for row in receipt['blocked']))
        self.assertFalse(any(r['resource_kind']=='face_field_rgba8' for r in receipt['resources']))
    def test_protected_ink_and_dimension_mismatch(self):
        add(self.source,self.m,FACE_NODE,'HeadSkin','surface_ink_draft',self.hair)
        self.refuse('protected face')
        r=self.record('face_protection_draft');self.m['maps'].remove(r);(self.source/r['path']).unlink()
        add(self.source,self.m,FACE_NODE,'HeadSkin','face_protection_draft',bytes([0])*32*32,32,32)
        self.refuse('different dimensions')
    def test_ink_requires_explicit_seed_and_nonempty(self):
        self.refuse('explicit --ink-centerline',ink_centerline=False)
        self.refuse('explicit --ink-centerline',ink_max_distance=7)
        r=self.record('surface_ink_draft');self.m['maps'].remove(r);(self.source/r['path']).unlink()
        r=add(self.source,self.m,HAIR_NODE,'HairBase','surface_ink_draft',bytes(SIZE*SIZE));self.refuse('some but not every')
        self.m['maps'].remove(r);(self.source/r['path']).unlink()
        add(self.source,self.m,HAIR_NODE,'HairBase','surface_ink_draft',bytes([255])*(SIZE*SIZE));self.refuse('some but not every')
    def test_existing_output_not_overwritten(self):
        self.output.mkdir();p=self.output/'keep';p.write_bytes(b'original')
        with self.assertRaisesRegex(ValueError,'fresh resource output'):
            self.run_valid()
        self.assertEqual(p.read_bytes(),b'original')
    def test_published_partial_artifact(self):
        root=Path(__file__).parent/'proof/bundle';digest=SHA((root/'pigment-manifest.json').read_bytes())
        receipt=a.run(root,self.output,digest,allow_incomplete=True)
        self.assertEqual({r['resource_kind'] for r in receipt['resources']},{'base_color','hair_band_gray8'})
        self.assertEqual(len(receipt['blocked']),2);self.assertTrue(receipt['incomplete'])


if __name__=='__main__':unittest.main()
