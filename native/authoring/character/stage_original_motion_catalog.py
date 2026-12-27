"""Stage an optional Fate-original action family; never modify the baseline.
The alternative physical template differs only in its signed Move clip.
"""
import argparse, hashlib, json, pathlib, subprocess
p=argparse.ArgumentParser()
p.add_argument('root',type=pathlib.Path);p.add_argument('clips',type=pathlib.Path);p.add_argument('native_guard',type=pathlib.Path);p.add_argument('project',type=pathlib.Path)
a=p.parse_args(); root=a.root.resolve()
def h(b):return hashlib.sha256(b).hexdigest()
def link(path):return {'path':str(path.relative_to(root)),'sha256':h(path.read_bytes())}
def signed(item):
 path=(root/item['path']).resolve()
 assert path.is_relative_to(root) and h(path.read_bytes())==item['sha256']
 return path
def put(path, data):
 if path.exists():
  assert path.read_bytes()==data, f'existing content differs: {path}'
 else:path.write_bytes(data)
def enc(v):return (json.dumps(v,indent=2)+'\n').encode()
proj=json.loads(a.project.read_bytes())
heights=json.loads(signed(proj['editor_original_height_families']).read_bytes())
variants=[]
for v in heights['variants']:
 name=v['id']; baseline=signed(v['physical_template']); original=json.loads(baseline.read_bytes())
 m=original['character']['locomotion']['move']; source=(baseline.parent/m['path']).resolve()
 assert source.is_relative_to(root) and h(source.read_bytes())==m['sha256']
 clip=(a.clips/name/f'fate-b25-expressive-{name}.motion.json').resolve()
 subprocess.run([str(a.native_guard.resolve()),str(source),str(clip)],check=True)
 dest=baseline.parent/clip.name;put(dest,clip.read_bytes())
 new=json.loads(baseline.read_bytes())
 new['character']['locomotion']['move']={'path':dest.name,'sha256':h(dest.read_bytes())}
 output=baseline.parent/'fate-b25-expressive-template.project.json';put(output,enc(new))
 assert json.loads(output.read_bytes())['character']['locomotion']['move']['sha256']==h(dest.read_bytes())
 restored=json.loads(output.read_bytes());restored['character']['locomotion']['move']=m
 assert restored==original and h(baseline.read_bytes())==v['physical_template']['sha256']
 variants.append({'height':name,'baseline_template':v['physical_template'],'expressive_template':link(output)})
catalog=root/'original-motion-catalog.json';put(catalog,enc({'version':1,'variants':variants}))
proj['editor_original_motion_catalog']=link(catalog)
proj['editor_original_motion']='expressive'
put(root/'motion-expressive-candidate.project.json',enc(proj))
print(catalog, len(variants), 'signed variant templates verified, baseline all unchanged')
