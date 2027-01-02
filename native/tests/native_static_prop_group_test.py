"""Actual bounded atomic native prop-group Recipe authoring fixture."""
import copy
import json
import sys
import struct
from pathlib import Path
from native_environment_revision_test import create_fixture, invoke_fixture
from native_saved_project_fork_test import dump, inventory, sha
from native_character_revision_test import glb_variant


def prepare(source, mode):
    base, p, _, recipe = create_fixture(source)
    doc = json.loads(recipe.read_bytes())
    prop = doc['static_instances'][0]
    prop.update(position_meters=[20,0,0],yaw_degrees=15,uniform_scale=.75,
                base_color_linear=[.25,.5,.75],casts_scene_shadow=False)
    prop.pop('collision_mode')
    visual = copy.deepcopy(prop)
    visual.update(id='visual',asset_manifest='candidate/navigation.asset.json',
                  runtime_sha256=sha(base/'candidate/navigation_ring.glb'),
                  position_meters=[40,1,0],yaw_degrees=-30,uniform_scale=.5,
                  collision_mode='visual_only',casts_scene_shadow=True)
    box = copy.deepcopy(prop)
    box.update(id='box',position_meters=[60,0,0],collision_mode='box',
               collision_box={'center_meters':[1,0,1],'half_extents_meters':[1,.125,1]})
    partition = copy.deepcopy(prop)
    partition.update(id='partition',position_meters=[80,0,0],collision_partition=True)
    doc['static_instances'] = [prop,visual,box,partition]
    if mode=="--capacity":
        for i in range(59):
            row=copy.deepcopy(visual)
            row.update(id=f'filler-{i}',position_meters=[100+i*10,0,0])
            doc['static_instances'].append(row)
    if mode=="--collapse":
        prop["position_meters"]=[0,0,0]
        visual["position_meters"]=[.000001,0,0]
    if mode=="--edge-collapse":
        # Valid actual visual-only local narrow ring tiles. At the original
        # x=40 their 5um scaled x-edge survives f32, but at x=940 it collapses.
        payload=base/"candidate/navigation_ring.glb"
        def narrow(j):
            assert j["accessors"][0]["max"]==[3,0,3]
            j["accessors"][0]["max"][0]=.00001
        raw=bytearray(glb_variant(payload.read_bytes(),narrow))
        offset=20+struct.unpack_from("<I",raw,12)[0]+8
        for i in (2,3):
            assert struct.unpack_from("<f",raw,offset+12*i)[0]==3
            struct.pack_into("<f",raw,offset+12*i,.00001)
        payload.write_bytes(raw)
        m=base/"candidate/navigation.asset.json";manifest=json.loads(m.read_bytes())
        manifest["runtime"]["sha256"]=sha(payload);dump(m,manifest)
        visual["runtime_sha256"]=sha(payload)
        visual["yaw_degrees"]=0
    if mode=="--group-ui":
        # Same bound asset closure as CPU; place the two selected prop
        # groups within the original base bounds and keep a taller unselected
        # box/partition, so the ordinary camera's implicit fit cannot shift.
        prop.update(position_meters=[1,.25,1],uniform_scale=.25,yaw_degrees=0)
        visual.update(position_meters=[5,.25,1],uniform_scale=.25,yaw_degrees=0,
                      base_color_linear=[.75,.25,.5])
        box.update(position_meters=[10,1.25,0],uniform_scale=.25)
        partition.update(position_meters=[13,1.25,0],uniform_scale=.25)
    dump(recipe,doc)
    return base,p,recipe,doc


def main(exe,source,ui=False):
    for mode in (("--group-ui",) if ui else ("","--capacity","--collapse","--edge-collapse")):
        base,p,recipe,original=prepare(source,mode)
        print(f'Retained private generated group fixture: {base}',flush=True)
        before=inventory(base)
        invoke_fixture(exe,base,*([mode] if mode else []))
        after=inventory(base)
        if mode and mode!="--group-ui":
            assert before==after
            continue
        assert before.keys()==after.keys() and {k for k in before if before[k]!=after[k]}=={recipe.name}
        saved=json.loads(recipe.read_bytes())
        expected=copy.deepcopy(original)
        # Compare canonical explicit fields after the existing writer removes
        # defaults (mesh mode, zero yaw, unit scale, default shadow=true).
        for index,ident in enumerate(('static-1','static-2')):
            item=copy.deepcopy(original['static_instances'][index]);item['id']=ident
            item['position_meters']=[a+b for a,b in zip(item['position_meters'],(0,.5,4) if ui else (2,.5,-3))]
            expected['static_instances'].append(item)
        for doc in (saved,expected):
            for row in doc['static_instances']:
                if row.get('collision_mode')=='mesh':row.pop('collision_mode')
                if row.get('casts_scene_shadow') is True:row.pop('casts_scene_shadow')
                if row.get("yaw_degrees")==0:row.pop("yaw_degrees")
        assert saved==expected, 'Only two exact translated copies may be appended.'


if __name__=='__main__':
    assert len(sys.argv)==3 or (len(sys.argv)==4 and sys.argv[3]=="--ui")
    main(*(Path(x).resolve(strict=True) for x in sys.argv[1:3]),ui=len(sys.argv)==4)
