"""Sign original head source and stage only scene dependencies from the
existing Fate street project. No existing character source is copied.
"""
import json,hashlib,struct,shutil,sys
from pathlib import Path
import numpy as np
from PIL import Image
source=Path(sys.argv[1]).resolve();art=Path(sys.argv[2]).resolve();out=art/'project';out.mkdir(exist_ok=True)
sha=lambda b:hashlib.sha256(b).hexdigest()
base=json.loads(source.read_text())
def copy(rel):
 rel=Path(rel);assert not rel.is_absolute() and '..' not in rel.parts
 src=source.parent/rel;dest=out/rel;dest.parent.mkdir(parents=True,exist_ok=True)
 if src.is_dir():shutil.copytree(src,dest,dirs_exist_ok=True)
 else:shutil.copyfile(src,dest)
for key in ('recipe','brick_lockfile'):copy(base[key])
copy(Path(base['asset_manifest']).parent)
recipe=json.loads((source.parent/base['recipe']).read_text())
for inst in recipe.get('static_instances',[]):copy(Path(inst['asset_manifest']).parent)
copy('fidelity')
# Keep the street and fidelity only. Replace entire existing actor binding,
# including all locomotion and NPCs, with the newly authored Fate head.
p={k:v for k,v in base.items() if k not in ('character','additional_actors')}
p['fidelity']['default']='classic-cel'
body=(art/'fate-original-body-v01.glb').is_file()
kind='body' if body else 'head'
asset_dir=out/f'fate-original-{kind}';asset_dir.mkdir(exist_ok=True)
glb=art/f'fate-original-{kind}-v01.glb';shutil.copyfile(glb,asset_dir/glb.name);raw=glb.read_bytes();digest=sha(raw)
n=struct.unpack_from('<I',raw,12)[0];g=json.loads(raw[20:20+n])
manifest={'asset':{'id':f'fate.character.original.{kind}.v01','version':'0.1.0','name':f'Fate original anime {kind} v01 (authoring candidate)','type':'CharacterAsset'},'semantic':{'category':'character','subtype':'skinned_mesh','tags':['fate-original','authoring-candidate']},'runtime':{'format':'glb','entry':glb.name,'sha256':digest},'compatibility':{'fate_asset_protocol':'>=0.1 <0.2','engine':'>=0.1.0'},'dependencies':[],'provenance':{'author':'Fate Engine project, original generated source authored for this project','source':'native/authoring/character/generate_fate_head.py' + (' + generate_fate_body.py' if body else '') + '; no imported character/VRoid assets'},'license':{'id':'Fate-Internal-Original','commercial_use':True,'redistribution':False,'derivatives':True,'attribution':'project-owner'}}
(asset_dir/'character.asset.json').write_text(json.dumps(manifest,indent=2)+'\n')
# Own continuous signed face threshold field in projected face UV, no borrowed
# SDF texture. High protection around central eye/cheek and low painted tint.
N=512;y,x=np.mgrid[0:N,0:N];u=x/(N-1);v=1-y/(N-1)
threshold=np.clip(.36+.38*u+.075*np.exp(-((v-.33)/.21)**2)*np.sin(2*np.pi*u),0,1)
protect=.12*np.exp(-((u-.5)/.21)**2-((v-.52)/.18)**2)
paint=np.zeros_like(threshold)
rgba=np.stack([threshold,protect,paint,np.ones_like(threshold)],axis=2)
face=out/'fate-face-field-v01.png';Image.fromarray(np.rint(rgba*255).astype('uint8'),'RGBA').save(face)
mats={}
eye_fit=any('FATE_ID_OriginalEyeOpen' in m.get('extras',{}).get('targetNames',[]) for m in g['meshes'])
body_fit=any(m.get('extras',{}).get('targetNames')==['FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'] for m in g['meshes'])
for mat in g['materials']:
 name=mat['name'];semantic='Skin' if name in ('Fate_Head_Skin','Fate_Neck_Skin') else 'Eye' if 'Fate_Eye_' in name else 'Hair' if 'Fate_Hair_' in name else 'Generic'
 m={'semantic':semantic,'region':'Face' if name=='Fate_Head_Skin' else ''}
 if name=='Fate_Head_Skin':
  m['face_field']={'head':'Fate_Head','png':face.name,'sha256':sha(face.read_bytes()),'softness':.025,'seam':.045,'shadow':.29,'light':.84,'shadow_fill_luma':.53}
 if body_fit and name in ('Fate_BaseBody_Neutral','Fate_Original_Tailored_Vest','Fate_Original_Pleated_Skirt'):
  m['region']={'Fate_BaseBody_Neutral':'Fate.BodyFit.Base','Fate_Original_Tailored_Vest':'Fate.BodyFit.Vest','Fate_Original_Pleated_Skirt':'Fate.BodyFit.Skirt'}[name]
 if name=='Fate_Original_Ponytail_Tie':m['region']='Fate.HairModule.Accessory'
 if eye_fit and name in ('Fate_Eye_Surface','Fate_Eyelid_Ink'):m['region']='Fate.EyeFit.Lens' if name=='Fate_Eye_Surface' else 'Fate.EyeFit.Lid'
 mats[name]=m
mat=out/'fate-head-v01.material.json';mat.write_text(json.dumps({'version':1,'materials':mats},indent=2)+'\n')
p['character']={'asset_manifest':str((asset_dir/'character.asset.json').relative_to(out)), 'position_meters':[2.65,0.0,0.0], 'binding':'scene','material_profile':{'path':mat.name,'sha256':sha(mat.read_bytes())}}
for label,shapes in [('neutral',[]),('jaw',[( 'FATE_ID_JawTaper',1)]),('chin',[('FATE_ID_ChinLength',1)]),('cheek',[('FATE_ID_CheekFull',1)]),('combined',[('FATE_ID_JawTaper',.6),('FATE_ID_ChinLength',.5),('FATE_ID_CheekFull',.7)])]:
 d=json.loads(json.dumps(p))
 if shapes:
  mesh=next(i for i,m in enumerate(g['meshes']) if set(['FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull']).issubset(m.get('extras',{}).get('targetNames',[])))
  rawp=json.dumps({'version':1,'asset_sha256':digest,'shapes':[{'mesh':mesh,'target':name,'weight':weight} for name,weight in shapes]},indent=2).encode();ip=out/f'fate-{label}.identity.json';ip.write_bytes(rawp);d['character']['identity_profile']={'path':ip.name,'sha256':sha(rawp)}
 (out/f'fate-{label}.project.json').write_text(json.dumps(d,indent=2)+'\n')
if body_fit:
 mesh=next(i for i,m in enumerate(g['meshes']) if m.get('extras',{}).get('targetNames')==['FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'])
 for label,values in [('waist',[1,0,0]),('shoulder',[0,1,0]),('legs',[0,0,1]),('body-combined',[1,1,1]),('body-mid',[.5,.5,.5])]:
  shapes=[{'mesh':mesh,'target':name,'weight':w} for name,w in zip(['FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'],values) if w]
  rawp=json.dumps({'version':1,'asset_sha256':digest,'shapes':shapes},indent=2).encode();ip=out/f'fate-{label}.identity.json';ip.write_bytes(rawp);d=json.loads(json.dumps(p));d['character']['identity_profile']={'path':ip.name,'sha256':sha(rawp)}
  (out/f'fate-{label}.project.json').write_text(json.dumps(d,indent=2)+'\n')
if eye_fit:
 mesh=next(i for i,m in enumerate(g['meshes']) if 'FATE_ID_OriginalEyeOpen' in m.get('extras',{}).get('targetNames',[]))
 for label,target,w in [('eye-open','FATE_ID_OriginalEyeOpen',1),('eye-sharp','FATE_ID_OriginalEyeSharp',1),('eye-open-mid','FATE_ID_OriginalEyeOpen',.5),('eye-sharp-mid','FATE_ID_OriginalEyeSharp',.5)]:
  for combine in (False,True):
   shapes=[{'mesh':mesh,'target':target,'weight':w}]
   if combine:
    shapes+=json.loads((out/'fate-combined.identity.json').read_text())['shapes']
    if body_fit:shapes+=json.loads((out/'fate-body-combined.identity.json').read_text())['shapes']
   name=label+('-combined' if combine else '');rawp=json.dumps({'version':1,'asset_sha256':digest,'shapes':shapes},indent=2).encode();ip=out/f'fate-{name}.identity.json';ip.write_bytes(rawp);d=json.loads(json.dumps(p));d['character']['identity_profile']={'path':ip.name,'sha256':sha(rawp)};(out/f'fate-{name}.project.json').write_text(json.dumps(d,indent=2)+'\n')
assert not any('shino' in str(x).lower() or 'vroid' in str(x).lower() for x in out.rglob('*.vrm'))
print('Signed original '+kind+' and only existing scene dependencies',digest)
