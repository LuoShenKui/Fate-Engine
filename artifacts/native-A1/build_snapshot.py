from pathlib import Path
import subprocess,json,hashlib,shutil,tarfile,re,os
root=Path('/Users/zs/Projects/Fate-Engine-native-runtime')
out=Path('/private/tmp/fate-native-A1')
src=out/'source';src.mkdir()
entries={}
names=subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','-z'],cwd=root).decode().split('\0')
for name in sorted(set(names)):
 if not name or not (name.startswith(('native/','runtime/door_core/','style/','systems/brick/packages/door/','protocol/compliance/','tools/','.github/')) or name=='LICENSE'):continue
 if '/target/' in name or '__pycache__' in name:continue
 path=root/name
 if not path.is_file():continue
 data=path.read_bytes();entries[name]=hashlib.sha256(data).hexdigest()
 target=src/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
 if os.access(path,os.X_OK):target.chmod(0o755)
manifest={'head':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),'dirty':True,'files':entries}
(out/'source-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
lock=json.loads((src/'native/dependencies.lock.json').read_text())
cache=Path('/private/tmp/fate-room-1214/cache')
overrides=[]
dep_root=out/'dependencies';dep_root.mkdir()
seen=set();deps=[]
for entry in lock['dependencies']:
 key=(entry['repository'],entry['commit'])
 if key in seen:continue
 seen.add(key)
 repo=Path(entry['repository']).name.removesuffix('.git')
 commit=entry['commit']; archive=cache/(repo+'-'+commit+'.tar.gz')
 assert archive.is_file(),archive
 with tarfile.open(archive) as t:
  assert t.pax_headers.get('comment')==commit
  for member in t.getmembers():
   path=Path(member.name);assert not path.is_absolute() and '..' not in path.parts
   assert path.parts[0]==repo+'-'+commit
  t.extractall(dep_root,filter='data')
 directory=dep_root/(repo+'-'+commit)
 deps.append({'repository':key[0],'commit':commit,'archive_sha256':hashlib.file_digest(archive.open('rb'),'sha256').hexdigest()})
 name={'SDL':'SDL3','bgfx.cmake':'bgfx_cmake','JoltPhysics':'jolt','ozz-animation':'ozz','recastnavigation':'recast'}.get(repo,repo)
 overrides.append(f'-DFETCHCONTENT_SOURCE_DIR_{name.upper()}={directory}')
(out/'dependencies.json').write_text(json.dumps(deps,indent=2))
(out/'overrides.json').write_text(json.dumps(overrides))
print('Snapshot:',len(entries),'files;',len(deps),'fixed source archives; no prior build outputs')
