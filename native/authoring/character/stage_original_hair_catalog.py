"""Stage project-local signed original hair module catalog from three verified assets.
Editor catalog is independent of scene/game asset binding; selected member is a normal CharacterAsset.
"""
import sys,json,hashlib,shutil,struct
from pathlib import Path
bob,pixie,pony=[Path(x).resolve() for x in sys.argv[1:4]]
root=bob/'project';assert root.is_dir()
entries=[]
for ident,label,src in [('bob','Shoulder bob',bob),('pixie','Short side sweep',pixie),('ponytail','High ponytail',pony)]:
 p=src/'project';desc=json.loads((p/'fate-neutral.project.json').read_text());a=desc['character'];manifest=json.loads((p/a['asset_manifest']).read_text())
 asset_dir=root/f'original-hair-{ident}';asset_dir.mkdir(exist_ok=True)
 payload=p/a['asset_manifest'];payload=payload.parent/manifest['runtime']['entry'];raw=payload.read_bytes()
 assert hashlib.sha256(raw).hexdigest()==manifest['runtime']['sha256']
 shutil.copyfile(payload,asset_dir/payload.name);manifest['asset']['id']=f'fate.character.original.body.hair.{ident}.v01';manifest['asset']['name']=f'Fate original {label} candidate'
 (asset_dir/'character.asset.json').write_text(json.dumps(manifest,indent=2)+'\n')
 mat=json.loads((p/a['material_profile']['path']).read_text())
 if 'Fate_Original_Ponytail_Tie' in mat['materials']:mat['materials']['Fate_Original_Ponytail_Tie']['region']='Fate.HairModule.Accessory'
 matpath=root/f'original-hair-{ident}.material.json';matdata=json.dumps(mat,indent=2).encode();matpath.write_bytes(matdata)
 entries.append({'id':ident,'label':label,'asset_manifest':str((asset_dir/'character.asset.json').relative_to(root)),'asset_sha256':manifest['runtime']['sha256'],'material_profile':{'path':matpath.name,'sha256':hashlib.sha256(matdata).hexdigest()}})
catalog={'version':1,'variants':entries};data=json.dumps(catalog,indent=2).encode();fn='original-hair-catalog.json';(root/fn).write_bytes(data)
desc=json.loads((root/'fate-neutral.project.json').read_text());desc['editor_hair_modules']={'path':fn,'sha256':hashlib.sha256(data).hexdigest()};desc['character']['asset_manifest']=entries[0]['asset_manifest'];desc['character']['material_profile']=entries[0]['material_profile']
# Preserve deliberately nonzero face and body parameters across module switches.
face=json.loads((root/'fate-combined.identity.json').read_text());body=json.loads((root/'fate-body-mid.identity.json').read_text());face['shapes']+=body['shapes'];eye=root/'fate-eye-sharp-mid.identity.json'
if eye.is_file():face['shapes']+=json.loads(eye.read_text())['shapes']
raw=json.dumps(face,indent=2).encode();name='hair-catalog.initial.identity.json';(root/name).write_bytes(raw);desc['character']['identity_profile']={'path':name,'sha256':hashlib.sha256(raw).hexdigest()}
(root/'hair-catalog.project.json').write_text(json.dumps(desc,indent=2)+'\n')
print(root/'hair-catalog.project.json',[(e['id'],e['asset_sha256']) for e in entries])
