"""Stage a cooked original identity in the existing signed native player project.
The template must be an original physical project with identical rig/motion.
"""
from pathlib import Path
import hashlib,json,shutil,sys
template,out=map(Path,sys.argv[1:]);out=out.resolve();template=template.resolve()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
receipt=json.loads((out/'identity-cook-receipt.json').read_text())
glb=out/'fate-original-body-v01.glb';assert sha(glb)==receipt['cooked_asset_sha256']
project=json.loads(template.read_text());actor=project['character'];assert actor['binding']=='player' and not project.get('additional_actors')
manifest=template.parent/actor['asset_manifest'];m=json.loads(manifest.read_text())
assert 'fate-original' in m['semantic']['tags']
dest=out/'project';assert not dest.exists()
shutil.copytree(template.parent,dest)
newmanifest=dest/actor['asset_manifest'];shutil.copyfile(glb,newmanifest.parent/m['runtime']['entry'])
m['runtime']['sha256']=sha(glb);m['asset']['id']='fate.character.original.cooked.'+sha(glb)[:16];m['asset']['name']='Fate cooked original identity'
m['provenance']['source']+='; Native identity snapshot '+receipt['source_identity_sha256']+'; source GLB '+receipt['source_asset_sha256']
newmanifest.write_text(json.dumps(m,indent=2)+'\n')
material=dest/actor['material_profile']['path'];mats=json.loads(material.read_text())
for mat in mats['materials'].values():
 if mat.get('region') in ('Fate.EyeFit.Lens','Fate.EyeFit.Lid','Fate.BodyFit.Base','Fate.BodyFit.Vest','Fate.BodyFit.Skirt'):
  mat['region']=''
material.write_text(json.dumps(mats,indent=2)+'\n');actor['material_profile']['sha256']=sha(material)
actor.pop('identity_profile',None);actor.pop('hair_catalog',None)
for p in dest.glob('*.project.json'):p.unlink()
for p in dest.glob('*.identity.json'):p.unlink()
p=dest/'fate-cooked-jog.project.json';p.write_text(json.dumps(project,indent=2)+'\n')
print(p)
