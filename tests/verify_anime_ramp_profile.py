# SPDX-License-Identifier: MPL-2.0
"""Validate committed host-neutral profile data, including semantic constraints."""
import copy
import json
from pathlib import Path
import jsonschema
ROOT = Path(__file__).resolve().parents[1]
schema = json.loads((ROOT/'style/rendering/contracts/anime-ramp-profile.schema.json').read_text())
profile = json.loads((ROOT/'style/profiles/anime/programmable-cel-v1.json').read_text())

def validate(p):
    jsonschema.Draft202012Validator(schema).validate(p)
    keys = set()
    for item in p['materialOverrides']:
        key = item['semantic'], item['region']
        if key in keys or (key[1]=='Face' and key[0]!='Skin') or (key[1]=='Line' and key[0]!='Generic'):
            raise ValueError('invalid or duplicate semantic/region')
        keys.add(key)
    for r in [p['defaultRamp']] + [item['ramp'] for item in p['materialOverrides']]:
        edges = r['thresholds']
        if len(edges)!=len(r['colors'])-1 or len(r['softness'])!=len(edges) or any(a>=b for a,b in zip(edges,edges[1:])):
            raise ValueError('invalid ramp edge count/order')

validate(profile)
mutations = [lambda p:p.update(track='PBR_PHYSICAL'), lambda p:p['defaultRamp']['thresholds'].reverse(),
             lambda p:p['defaultRamp']['softness'].pop(), lambda p:p['materialOverrides'].append(p['materialOverrides'][0]),
             lambda p:p['materialOverrides'][0].update(semantic='Hair'), lambda p:p['defaultRamp']['colors'][0].update(r=5),
             lambda p:p['defaultRamp'].pop('antialias')]
for mutate in mutations:
    p = copy.deepcopy(profile); mutate(p)
    try: validate(p)
    except (jsonschema.ValidationError, ValueError): continue
    raise AssertionError('Invalid profile accepted')
print(f'{1+len(mutations)} profile cases passed')

# Explicit artist regions are exact, bounded ASCII names with semantic fallback.
valid=copy.deepcopy(profile)
valid["materialOverrides"].append({"semantic":"Cloth","region":"Artist.DarkFabric","ramp":copy.deepcopy(valid["defaultRamp"])})
validate(valid)
for bad in ["Artist.", "Artist.1fabric", "Artist.Dark/Fabric", "Artist.A"+24*"a", "Artist.Dark\n", "Artist.暗布", "artist.DarkFabric"]:
    p=copy.deepcopy(valid);p["materialOverrides"][-1]["region"]=bad
    try:validate(p)
    except (jsonschema.ValidationError, ValueError):continue
    raise AssertionError(f"Malformed artist region accepted: {bad!r}")
print("Artist region: one valid and seven malformed cases passed")
