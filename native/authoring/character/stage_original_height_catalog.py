"""Stage signed original height choices without changing any existing source.
Face/shoulder/hair selection is a per-height signed base catalog; each height
also owns the exact compatible signed physical/motion template."""
from pathlib import Path
import hashlib,json,shutil,sys
root=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
base=root/'body-family-native-01/project'
assert not out.exists();shutil.copytree(base,out,ignore=shutil.ignore_patterns('cooked-characters','.fate-cook-pending','*.fate-write'))
sha=lambda b:hashlib.sha256(b).hexdigest()
def write(p,j):
 p.parent.mkdir(parents=True,exist_ok=True);b=(json.dumps(j,indent=2)+'\n').encode();p.write_bytes(b);return {'path':p.relative_to(out).as_posix(),'sha256':sha(b)}
source=out/'body-regression.project.json';doc=json.loads(source.read_text());catalog=json.loads((out/doc['editor_original_base_families']['path']).read_text());assert catalog['version']==2
entries=[{'id':'standard','label':'Standard adult','offset_m':0.0,'base_catalog':doc['editor_original_base_families'],'physical_template':doc['editor_character_cook_template']}]
for h,amount,label in [('short',-.065,'Short adult (-6.5 cm)'),('tall',.075,'Tall adult (+7.5 cm)')]:
 family_dir=out/'height-families'/h
 families=[]
 for f in catalog['families']:
  face=f['face'];body=f['silhouette'];ref=json.loads((out/f['hair_catalog']['path']).read_text());variants=[]
  for v in ref['variants']:
   hair=v['id'];name=face+'-'+hair;origin=out/v['asset_manifest'];folder=family_dir/f['id']/hair
   shutil.copytree(origin.parent,folder);manifest=folder/origin.name;m=json.loads(manifest.read_text())
   author=root/'height-family-native-01'/h/body/name;data=(author/'height-locked.glb').read_bytes();receipt=json.loads((author/'topology-lock-receipt.json').read_text())
   assert receipt['height_m']==amount and sha(data)==receipt['locked_sha256']
   assert receipt['source_sha256']==v['asset_sha256']
   (folder/m['runtime']['entry']).write_bytes(data);m['runtime']['sha256']=sha(data);m['asset']['id']=f'fate.character.original.height.{h}.{f["id"]}.{hair}'
   m['asset']['name']+=f' / {label}';m['provenance']['source']+='; topology-locked original height/rest transform'
   write(manifest,m);mat=folder/Path(v['material_profile']['path']).name;assert sha(mat.read_bytes())==v['material_profile']['sha256']
   variants.append({**v,'asset_manifest':manifest.relative_to(out).as_posix(),'asset_sha256':sha(data),'material_profile':{'path':mat.relative_to(out).as_posix(),'sha256':sha(mat.read_bytes())}})
  families.append({**f,'hair_catalog':write(family_dir/f['id']/'hair-catalog.json',{'version':1,'variants':variants})})
 bc=write(family_dir/'base-families.json',{'version':2,'families':families})
 tpl_root=out/'height-physical-template'/h
 physical=root/('body-height-short-01' if h=='short' else 'body-height-tall-01')/'physical/project'
 shutil.copytree(physical,tpl_root);p=tpl_root/('fate-short-stride46.project.json' if h=='short' else 'fate-tall-physical-jog.project.json')
 entries.append({'id':h,'label':label,'offset_m':amount,'base_catalog':bc,'physical_template':{'path':p.relative_to(out).as_posix(),'sha256':sha(p.read_bytes())}})
doc['editor_original_height_families']=write(out/'height-families.json',{'version':1,'variants':entries})
write(out/'height-regression.project.json',doc)
print(out/'height-regression.project.json')
