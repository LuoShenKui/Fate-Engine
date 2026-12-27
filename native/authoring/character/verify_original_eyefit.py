"""Reproduce real signed native project and negative checks on grouped eye fixture.
Run against the same original cooked project from prepare_original_head_project.py.
"""
import hashlib,json,struct,subprocess,sys
from pathlib import Path
exe=Path(sys.argv[1]).resolve();p=Path(sys.argv[2]).resolve();doc=json.loads((p/'fate-neutral.project.json').read_text());a=json.loads((p/doc['character']['asset_manifest']).read_text());raw=(p/doc['character']['asset_manifest']).parent.joinpath(a['runtime']['entry']).read_bytes()
g=json.loads(raw[20:20+struct.unpack_from('<I',raw,12)[0]])
head=next(i for i,m in enumerate(g['meshes']) if 'FATE_ID_OriginalEyeOpen' in m.get('extras',{}).get('targetNames',[]));lens=next(i for i,m in enumerate(g['meshes']) if m.get('name')=='Fate_Eye_Surface_L')
for name,shapes in [('both',[{'mesh':head,'target':'FATE_ID_OriginalEyeOpen','weight':.5},{'mesh':head,'target':'FATE_ID_OriginalEyeSharp','weight':.5}]),('wrong-mesh',[{'mesh':lens,'target':'FATE_ID_OriginalEyeOpen','weight':1}]),('direct-dependent',[{'mesh':lens,'target':'FATE_EYE_DRAFT_Round','weight':1}]),('duplicate',[{'mesh':head,'target':'FATE_ID_OriginalEyeOpen','weight':.5}]*2)]:
 d=json.loads(json.dumps(doc));b=json.dumps({'version':1,'asset_sha256':a['runtime']['sha256'],'shapes':shapes}).encode();fn=f'negative-eye-{name}.identity.json';(p/fn).write_bytes(b);d['character']['identity_profile']={'path':fn,'sha256':hashlib.sha256(b).hexdigest()};(p/f'negative-eye-{name}.project.json').write_text(json.dumps(d))
d=json.loads(json.dumps(doc));m=json.loads((p/d['character']['material_profile']['path']).read_text());m['materials']['Fate_Eye_Surface']['region']='';b=json.dumps(m).encode();fn='negative-eye-unsigned.material.json';(p/fn).write_bytes(b);d['character']['material_profile']={'path':fn,'sha256':hashlib.sha256(b).hexdigest()};(p/'negative-eye-unsigned.project.json').write_text(json.dumps(d))
cases=[]
positives=['neutral','jaw','chin','cheek','combined','waist','shoulder','legs','body-combined','body-mid','eye-open','eye-sharp','eye-open-mid','eye-sharp-mid','eye-open-combined','eye-sharp-combined','eye-open-mid-combined','eye-sharp-mid-combined']
for f,expected in [(p/f'fate-{s}.project.json',0) for s in positives]+[(f,1) for f in sorted(p.glob('negative-eye-*.project.json'))]:
 r=subprocess.run([str(exe),'--check-project',str(f)],capture_output=True,text=True);cases.append({'project':f.name,'expected':expected,'exit':r.returncode,'diagnostic':r.stderr+r.stdout})
(p.parent/'eyefit-native-check-receipt.json').write_text(json.dumps(cases,indent=2))
assert all(c['exit']==c['expected'] for c in cases)
print(len(cases),'signed checks passed')
