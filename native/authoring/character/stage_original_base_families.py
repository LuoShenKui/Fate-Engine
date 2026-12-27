"""Stage two original face archetypes *each* with three signed hair choices.
The native editor validates bounded scope and remaps committed identity on
actual selection; this script only authors the catalog and initial project.
"""
from pathlib import Path
import hashlib,json,shutil,sys
args=[Path(x).resolve() for x in sys.argv[1:]]
assert len(args)==8
out,template,*sources=args
assert not out.exists();out.mkdir(parents=True)
main=sources[0]/'project';d=json.loads((main/'fate-neutral.project.json').read_text())
def copy_deps(rel):
 src=main/rel;dest=out/rel;dest.parent.mkdir(parents=True,exist_ok=True)
 if src.is_dir():shutil.copytree(src,dest,dirs_exist_ok=True)
 else:shutil.copyfile(src,dest)
for key in ('recipe','brick_lockfile'):copy_deps(d[key])
copy_deps(Path(d['asset_manifest']).parent)
recipe=json.loads((main/d['recipe']).read_text())
for inst in recipe.get('static_instances',[]):copy_deps(Path(inst['asset_manifest']).parent)
copy_deps('fidelity')
sha=lambda b:hashlib.sha256(b).hexdigest()
def signed(path,doc):
 b=json.dumps(doc,indent=2).encode();path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(b)
 return {'path':path.relative_to(out).as_posix(),'sha256':sha(b)}
families=[];members=[]
for index,(fid,label) in enumerate([('classic','Classic original'),('short','Short lower face')]):
 entrylist=[]
 familydir=out/'families'/fid
 for j,(hid,hlabel) in enumerate([('bob','Graphic bob'),('pixie','Short side sweep'),('ponytail','High ponytail')]):
  src=sources[index*3+j]/'project';nd=json.loads((src/'fate-neutral.project.json').read_text());actor=nd['character']
  oldmanifest=src/actor['asset_manifest'];manifest=json.loads(oldmanifest.read_text());assert manifest['license']['id']=='Fate-Internal-Original'
  folder=familydir/hid;folder.mkdir(parents=True)
  data=(oldmanifest.parent/manifest['runtime']['entry']).read_bytes();assert sha(data)==manifest['runtime']['sha256']
  (folder/'character.glb').write_bytes(data);manifest['runtime']['entry']='character.glb'
  manifest['asset']['id']=f'fate.character.original.base.{fid}.hair.{hid}';manifest['asset']['name']=f'Fate {label} / {hlabel}'
  mp=folder/'character.asset.json';mp.write_text(json.dumps(manifest,indent=2)+'\n')
  old_mat=src/actor['material_profile']['path'];mat=json.loads(old_mat.read_text())
  for m in mat['materials'].values():
   if 'face_field' in m:
    f=m['face_field'];image=(old_mat.parent/f['png']).read_bytes();assert sha(image)==f['sha256'];(folder/f['png']).write_bytes(image)
  if 'Fate_Original_Ponytail_Tie' in mat['materials']:mat['materials']['Fate_Original_Ponytail_Tie']['region']='Fate.HairModule.Accessory'
  ml=signed(folder/'material.json',mat)
  entrylist.append({'id':hid,'label':hlabel,'asset_manifest':mp.relative_to(out).as_posix(),'asset_sha256':manifest['runtime']['sha256'],'material_profile':ml})
 families.append({'id':fid,'label':label,'hair_catalog':signed(familydir/'hair-catalog.json',{'version':1,'variants':entrylist})});members.append(entrylist)
d['editor_original_base_families']=signed(out/'base-families.json',{'version':1,'families':families})
d['editor_hair_modules']=families[0]['hair_catalog'];actor=d['character'];actor['asset_manifest']=members[0][0]['asset_manifest'];actor['material_profile']=members[0][0]['material_profile']
identity=json.loads((main/'fate-eye-open-mid-combined.identity.json').read_text());actor['identity_profile']=signed(out/'initial.identity.json',identity)
actor['original_iris_palette']={'hue':'violet','weight':1}
assert template.parent.name=='project'
shutil.copytree(template.parent,out/'physical-template')
d['editor_character_cook_template']={'path':'physical-template/'+template.name,'sha256':sha(template.read_bytes())}
(out/'base-families.project.json').write_text(json.dumps(d,indent=2)+'\n')
print(out/'base-families.project.json')
