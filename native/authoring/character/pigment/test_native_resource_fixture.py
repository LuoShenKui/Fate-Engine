#!/usr/bin/env python3
"""Synthetic-only signed Project compatibility proof for assembled pigment resources.

This program creates a known test skinned triangle with explicit UV0. It is NOT
an artist asset binder, never reads a user's Blender project, and never signs a
reviewed production draft. Run against the real Fate native --check-project.
"""
import argparse
import json
from pathlib import Path
from shutil import copyfile
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

import assemble_pigment_bundle as assembler
from test_assemble_pigment_bundle import create_fixture, SHA

NATIVE=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(NATIVE/'tests'))
from native_character_morph_import_test import make_fixture,wire


def stage(root):
    root.mkdir();draft=root/'synthetic-draft';create_fixture(draft)
    receipt=assembler.run(draft,root/'unsigned-resources',SHA((draft/'pigment-manifest.json').read_bytes()),
                          ink_centerline=True,ink_threshold=128,ink_max_distance=16)
    assert not receipt['uv0_verified'] and not receipt['signed_runtime_materials'] and not receipt['runtime_accepted']
    resources={r['resource_kind']:r for r in receipt['resources']}
    get=lambda k:(root/'unsigned-resources'/resources[k]['path']).read_bytes()
    project=root/'synthetic-native';project.mkdir();fixtures=NATIVE/'fixtures'
    for name in ('navigation.asset.json','navigation_ring.glb'):copyfile(fixtures/name,project/name)
    doc,binary,*_=make_fixture(fixtures/'skinned_triangle.glb');raw=bytearray(binary)
    def view(data):
        raw.extend(bytes(-len(raw)%4));i=len(doc['bufferViews']);doc['bufferViews'].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(data)))
        raw.extend(data);return i
    uv=len(doc['accessors']);doc['accessors'].append(dict(bufferView=view(struct.pack('<6f',0.,0.,1.,0.,0.,1.)),componentType=5126,type='VEC2',count=3))
    doc['images']=[dict(name='SyntheticBase',bufferView=view(get('base_color')),mimeType='image/png'),
                   dict(name='SyntheticHairGuide',bufferView=view(get('hair_band_gray8')),mimeType='image/png')]
    doc['textures']=[dict(source=0)];doc['materials']=[dict(name='SyntheticFace',pbrMetallicRoughness={'baseColorTexture':{'index':0}}),
                                                     dict(name='SyntheticHair',pbrMetallicRoughness={'baseColorTexture':{'index':0}})]
    for i,p in enumerate(doc['meshes'][0]['primitives']):p['attributes']['TEXCOORD_0']=uv;p['material']=i
    doc['buffers'][0]['byteLength']=len(raw);raw.extend(bytes(-len(raw)%4));glb=wire(doc,raw)
    (project/'actor.glb').write_bytes(glb)
    def save(name,value):
        data=(json.dumps(value,indent=2)+'\n').encode();(project/name).write_bytes(data);return SHA(data)
    manifest=json.loads((project/'navigation.asset.json').read_text());manifest['runtime']={'format':'glb','entry':'actor.glb','sha256':SHA(glb)}
    save('actor.asset.json',manifest);save('scene.json',{'version':1,'id':'synthetic-pigment-loader-test','steps':[]});save('bricks.json',{'version':1,'packages':[]})
    face=get('face_field_rgba8');ink=get('surface_ink_unsigned_distance_gray8')
    (project/'face.png').write_bytes(face);(project/'ink.png').write_bytes(ink)
    profile={'version':1,'materials':{
        'SyntheticFace':{'semantic':'Skin','region':'Face','face_field':{'png':'face.png','sha256':SHA(face),'head':'Root',
            'softness':.05,'seam':.035,'shadow':.2,'light':.83,'painted_shadow':{'strength':.3,'tint_linear':[.5,.2,.3]}}},
        'SyntheticHair':{'semantic':'Hair','region':'','hair_band':{'image':'SyntheticHairGuide','center':.68,'width':.16,'softness':.05,'strength':.6},
            'internal_ink_distance':{'png':'ink.png','sha256':SHA(ink),'resolution':64,'max_distance_texels':16,'half_width_texels':2,
                                     'strength':.65,'tint_linear_rgb':[.4,.3,.2]}}}}
    descriptor={'version':1,'recipe':'scene.json','brick_lockfile':'bricks.json','asset_manifest':'navigation.asset.json',
                'character':{'asset_manifest':'actor.asset.json','position_meters':[0,0,0],
                             'material_profile':{'path':'look.json','sha256':save('look.json',profile)}}}
    save('project.json',descriptor)
    # The assembler itself has not signed or modified the draft. These signed
    # files are explicitly constructed only for the isolated test triangle.
    return project,profile,descriptor,save


def verify(runtime,root):
    project,profile,descriptor,save=stage(root)
    result=subprocess.run([str(runtime),'--check-project',str(project/'project.json')],text=True,capture_output=True,timeout=45)
    if result.returncode:raise RuntimeError('Synthetic assembled resource load failed: '+result.stdout+result.stderr)
    print('Synthetic signed face/hair/ink compatibility load accepted (not real source UV0 proof).')
    # Re-sign a mismatched resolution in this isolated synthetic fixture so the
    # real loader must reject on format, not merely on stale digests.
    profile['materials']['SyntheticHair']['internal_ink_distance']['resolution']=128
    descriptor['character']['material_profile']['sha256']=save('look.json',profile);save('invalid.project.json',descriptor)
    result=subprocess.run([str(runtime),'--check-project',str(project/'invalid.project.json')],text=True,capture_output=True,timeout=45)
    if result.returncode==0 or 'Surface ink must be a square linear' not in result.stdout+result.stderr:
        raise RuntimeError('Wrong-resolution distance field did not fail native format gate: '+result.stdout+result.stderr)
    print('Correctly signed wrong-resolution synthetic ink rejected by native format gate.')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('runtime',type=Path);args=p.parse_args()
    with TemporaryDirectory() as folder:verify(args.runtime.resolve(strict=True),Path(folder)/'proof')
