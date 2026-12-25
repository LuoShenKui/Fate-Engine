#!/usr/bin/env python3
"""Portable signed native surface-ink schema fixture and negative controls.
Synthetic triangle/PNG only exercises the contract, not visual acceptance.
"""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from shutil import copyfile
import json,struct,subprocess,sys,zlib
from native_character_morph_import_test import make_fixture,wire

def chunk(tag,payload):
    return struct.pack('>I',len(payload))+tag+payload+struct.pack('>I',zlib.crc32(tag+payload)&0xffffffff)

def png(size,kind,raw):
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',size,size,8,kind,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b'')

def main(runtime,fixtures,legacy_only=False):
    fixtures=Path(fixtures);base,binary,*_=make_fixture(fixtures/'skinned_triangle.glb')
    rgba=png(2,6,bytes([0,255,255,255,255,100,100,100,255])*2)
    field=png(64,0,b''.join(bytes([0])+bytes(min(255,abs(x-31)*8) for x in range(64)) for _ in range(64)))
    signature=sha256(field).hexdigest()
    template={'png':'ink.png','sha256':signature,'resolution':64,'max_distance_texels':32,
              'half_width_texels':2,'strength':.65,'tint_linear_rgb':[.37,.4,.49]}
    with TemporaryDirectory() as folder:
        root=Path(folder)
        for item in ('navigation_ring.glb','navigation.asset.json'):copyfile(fixtures/item,root/item)
        manifest=json.loads((root/'navigation.asset.json').read_text())
        def save(name,doc):
            data=json.dumps(doc,separators=(',',':')).encode();(root/name).write_bytes(data);return sha256(data).hexdigest()
        save('scene.json',{'version':1,'id':'surface-ink-contract-test','steps':[]})
        save('bricks.json',{'version':1,'packages':[]})
        cases={
            'legacy':'','valid':'','zero':'','mask':'','hair':'','skin':'',
            'extra':'Invalid surface ink schema','face':'Surface ink requires ordinary',
            'eye':'Surface ink requires ordinary','blend':'Surface ink requires ordinary',
            'missing-texture':'Surface ink requires ordinary','missing-uv':'Surface ink requires bounded signed UV0',
            'out-of-uv':'Surface ink requires bounded signed UV0','wrong-resolution':'Surface ink must be a square linear',
            'resolution-fraction':'Surface ink resolution must be an integer','resolution-bool':'Surface ink resolution must be an integer',
            'bad-width':'Surface ink parameters out of bounds','bad-distance':'Surface ink parameters out of bounds',
            'bad-strength':'Surface ink parameters out of bounds','bad-tint':'Surface ink parameters out of bounds',
            'bad-number':'Surface ink numerical parameters required','bad-tint-length':'Surface ink tint requires',
            'bad-digest':'Surface ink image checksum mismatch','missing-file':'Surface ink image could not be opened',
            'not-grayscale':'Surface ink must be a square linear','corrupt-crc':'Surface ink must be a square linear',
            'trailing':'Surface ink must be a square linear','metadata':'Surface ink must be a square linear',
        }
        if legacy_only:cases={k:v for k,v in cases.items() if k in ('legacy','valid','mask','hair','skin')}
        for label,error in cases.items():
            doc=deepcopy(base);raw=bytearray(binary)
            def view(data):
                raw.extend(bytes(-len(raw)%4));i=len(doc['bufferViews']);doc['bufferViews'].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(data)));raw.extend(data);return i
            uv_values=[0.,0.,1.,0.,0.,1.] if label!='out-of-uv' else [-.2,0.,1.,0.,0.,1.]
            uv=len(doc['accessors']);doc['accessors'].append(dict(bufferView=view(struct.pack('<6f',*uv_values)),componentType=5126,type='VEC2',count=3))
            doc['images']=[dict(name='base',bufferView=view(rgba),mimeType='image/png')]
            doc['textures']=[dict(source=0)]
            mat={'name':'Vest','pbrMetallicRoughness':{'baseColorTexture':{'index':0}}}
            if label=='missing-texture':mat['pbrMetallicRoughness'].pop('baseColorTexture')
            if label=='blend':mat['alphaMode']='BLEND'
            if label=='mask':mat['alphaMode']='MASK';mat['alphaCutoff']=.5
            doc['materials']=[mat]
            for primitive in doc['meshes'][0]['primitives']:
                if label!='missing-uv':primitive['attributes']['TEXCOORD_0']=uv
                else:primitive['attributes'].pop('TEXCOORD_0',None)
                primitive['material']=0
            doc['buffers'][0]['byteLength']=len(raw);raw.extend(bytes(-len(raw)%4));actor=wire(doc,raw)
            (root/'actor.glb').write_bytes(actor)
            manifest['runtime']=dict(format='glb',entry='actor.glb',sha256=sha256(actor).hexdigest());save('actor.json',manifest)
            signed=deepcopy(template);mask=field
            slot={'semantic':'Cloth','region':'Artist.Vest'}
            if label=='face':slot.update(semantic='Skin',region='Face')
            if label=='eye':slot.update(semantic='Eye')
            if label=='hair':slot.update(semantic='Hair')
            if label=='skin':slot.update(semantic='Skin')
            if label=='extra':signed['unknown']=1
            if label=='zero':signed['strength']=0.
            if label=='wrong-resolution':signed['resolution']=128
            if label=='resolution-fraction':signed['resolution']=64.5
            if label=='resolution-bool':signed['resolution']=True
            if label=='bad-width':signed['half_width_texels']=9
            if label=='bad-distance':signed['max_distance_texels']=4
            if label=='bad-strength':signed['strength']=1.1
            if label=='bad-tint':signed['tint_linear_rgb']=[.4,-.1,.5]
            if label=='bad-tint-length':signed['tint_linear_rgb']=[.4,.5]
            if label=='bad-number':signed['half_width_texels']=True
            if label=='not-grayscale':mask=png(64,6,bytes([0])+bytes(64*4))
            if label=='corrupt-crc':mask=field[:45]+bytes([field[45]^1])+field[46:]
            if label=='trailing':mask=field+b'extra'
            if label=='metadata':mask=field[:33]+chunk(b'gAMA',struct.pack('>I',45455))+field[33:]
            (root/'ink.png').write_bytes(mask);signed['sha256']=sha256(mask).hexdigest()
            if label=='bad-digest':signed['sha256']='0'*64
            if label=='missing-file':signed['png']='absent.png'
            if label!='legacy':slot['internal_ink_distance']=signed
            digest=save('look.json',{'version':1,'materials':{'Vest':slot}})
            save('project.json',dict(version=1,recipe='scene.json',brick_lockfile='bricks.json',asset_manifest='navigation.asset.json',
                 character=dict(asset_manifest='actor.json',position_meters=[0,0,0],material_profile=dict(path='look.json',sha256=digest))))
            run=subprocess.run([runtime,'--check-project',str(root/'project.json')],text=True,capture_output=True,timeout=30)
            assert run.returncode==bool(error) and error in run.stdout+run.stderr,(label,run)
            print(label,'passed')
    print(f'{len(cases)} signed native surface ink project cases passed.')

if __name__=='__main__':main(*sys.argv[1:3],legacy_only='--legacy-only' in sys.argv)
