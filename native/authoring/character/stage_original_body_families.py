"""Stage independent narrow/regular original variants in a signed v2 catalog."""
from pathlib import Path
import hashlib,json,shutil,sys
here,base=map(Path,sys.argv[1:]);out=here/'project'
assert not out.exists()
shutil.copytree(base,out)
sha=lambda b:hashlib.sha256(b).hexdigest()
def write(path,doc):
 data=(json.dumps(doc,indent=2)+'\n').encode();path.write_bytes(data)
 return {'path':path.relative_to(out).as_posix(),'sha256':sha(data)}
p=out/'base-families.project.json';doc=json.loads(p.read_text())
catalog=out/doc['editor_original_base_families']['path'];config=json.loads(catalog.read_text())
assert config['version']==1
regular=list(config['families']);narrow=[]
for family in regular:
 fid=family['id'];family['silhouette']='regular';family['face']=fid
 refs=json.loads((out/family['hair_catalog']['path']).read_text())
 target=out/'families'/(fid+'-narrow');target.mkdir()
 variants=[]
 for v in refs['variants']:
  hid=v['id'];source=here/(fid+'-'+hid)
  report=json.loads((source/'silhouette-audit.json').read_text())
  assert len(report['cases'])==8 and all(not any(c[k] for k in ('body_self','vest_self','skirt_self','body_vest_pairs','body_skirt_pairs')) for c in report['cases'])
  asset_data=(source/'fate-original-body-v01.glb').read_bytes();assert sha(asset_data)==report['sha256']
  folder=target/hid;old=out/v['asset_manifest'];shutil.copytree(old.parent,folder)
  manifest=json.loads(old.read_text())
  manifest['asset']['id']=f'fate.character.original.base.{fid}.narrow.hair.{hid}'
  manifest['asset']['name']+= ' / Narrow shoulders'
  manifest['runtime']['sha256']=sha(asset_data)
  (folder/manifest['runtime']['entry']).write_bytes(asset_data)
  new=folder/old.name;write(new,manifest)
  material=folder/Path(v['material_profile']['path']).name
  assert sha(material.read_bytes())==v['material_profile']['sha256']
  variants.append({**v,'asset_manifest':new.relative_to(out).as_posix(),'asset_sha256':sha(asset_data),'material_profile':{'path':material.relative_to(out).as_posix(),'sha256':sha(material.read_bytes())}})
 narrow.append({'id':fid+'-narrow','label':family['label']+' / Narrow shoulders','hair_catalog':write(target/'hair-catalog.json',{'version':1,'variants':variants}),'silhouette':'narrow','face':fid})
config={'version':2,'families':regular+narrow}
doc['editor_original_base_families']=write(catalog,config)
write(p,doc)
print(p)
