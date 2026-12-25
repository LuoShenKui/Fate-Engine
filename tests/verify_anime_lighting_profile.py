# SPDX-License-Identifier: MPL-2.0
"""Validate portable lighting data and reject cross-field errors before rendering."""
import copy,json,math
from pathlib import Path
import jsonschema
ROOT=Path(__file__).resolve().parents[1]
SCHEMA=json.loads((ROOT/'style/rendering/contracts/anime-lighting-profile.schema.json').read_text())
PRESETS=ROOT/'style/profiles/anime/lighting'
def validate(p):
    jsonschema.validate(p,SCHEMA)
    if not p['id'].strip():raise ValueError('Empty ID')
    for rig in (p['scene'],p.get('character')):
        if rig is None:continue
        for role in ('key','fill','rim'):
            light=rig[role]; d=light['direction'];length=math.hypot(*d.values())
            if not math.isfinite(length) or length<1e-6 or length>1e6:raise ValueError('Invalid direction')
    keys=set()
    for o in p['materialOverrides']:
        s,r=o['semantic'],o['region'];key=(s,r)
        if key in keys or (r=='Face' and s!='Skin') or (r=='Line' and s!='Generic'):raise ValueError('Invalid or duplicate override')
        keys.add(key)
    def finite(v):
        if isinstance(v,dict):return all(finite(x) for x in v.values())
        if isinstance(v,list):return all(finite(x) for x in v)
        return not isinstance(v,(int,float)) or math.isfinite(v)
    if not finite(p):raise ValueError('Non-finite value')
assert {path.stem for path in PRESETS.glob('*.json')} >= {'day', 'night', 'indoor', 'backlight'}
checks=0
for path in sorted(PRESETS.glob('*.json')):
    p=json.loads(path.read_text());validate(p);checks+=1
    assert p['id']=='fate.lighting.'+path.stem;checks+=1
p=json.loads((PRESETS/'day.json').read_text());q=copy.deepcopy(p);q.pop('character');validate(q);checks+=1
for mutate in [lambda p:p.update(track='PBR_PHYSICAL'),lambda p:p['scene']['key'].update(direction=dict(x=0,y=0,z=0)),lambda p:p['scene']['fill'].update(strength=-1),lambda p:p['scene']['rim'].update(threshold=2),lambda p:p['defaultResponse'].update(key=2),lambda p:p['materialOverrides'].append(p['materialOverrides'][0]),lambda p:p['materialOverrides'][0].update(semantic='Hair'),lambda p:p['scene']['key']['color'].update(x=float('nan')),lambda p:p['scene']['key'].pop('strength'),lambda p:p['scene']['key'].update(direction=dict(x=1e7,y=0,z=0))]:
    q=copy.deepcopy(p);mutate(q)
    try:validate(q)
    except (ValueError,jsonschema.ValidationError):checks+=1
    else:raise AssertionError('Invalid data accepted')
print(f'{checks} lighting profile checks passed')

valid=copy.deepcopy(p)
valid["materialOverrides"].append({"semantic":"Cloth","region":"Artist.DarkFabric","response":copy.deepcopy(valid["defaultResponse"])})
validate(valid)
for bad in ["Artist.", "Artist.1fabric", "Artist.Dark/Fabric", "Artist.A"+24*"a", "Artist.Dark\n", "Artist.暗布", "artist.DarkFabric"]:
    q=copy.deepcopy(valid);q["materialOverrides"][-1]["region"]=bad
    try:validate(q)
    except (jsonschema.ValidationError, ValueError):continue
    raise AssertionError(f"Malformed lighting artist region accepted: {bad!r}")
print("Lighting artist region: one valid and seven malformed cases passed")
