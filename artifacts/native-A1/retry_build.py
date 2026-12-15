from pathlib import Path
import subprocess,time,json,os
out=Path('/private/tmp/fate-native-A1');base=Path('/private/tmp/fate-room-1214/cache/cmake/cmake/data/bin')
env=dict(os.environ);env.pop('MACOSX_DEPLOYMENT_TARGET',None);env['CARGO_NET_OFFLINE']='true';env['RUSTFLAGS']='-C link-arg=-mmacosx-version-min=27.0'
rows=[]
for name,cmd in [('build-host',[str(base/'cmake'),'--build',str(out/'build'),'--parallel','6']),('ctest-host',[str(base/'ctest'),'--test-dir',str(out/'build'),'--output-on-failure'])]:
 start=time.monotonic()
 with (out/(name+'.log')).open('w') as log:r=subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT)
 rows.append({'name':name,'argv':cmd,'env':{'CARGO_NET_OFFLINE':'true','RUSTFLAGS':env['RUSTFLAGS'],'MACOSX_DEPLOYMENT_TARGET':'unset'},'exit':r.returncode,'seconds':round(time.monotonic()-start,2)})
 (out/'retry-commands.json').write_text(json.dumps(rows,indent=2))
 print(name,r.returncode,flush=True)
 if r.returncode:raise SystemExit(r.returncode)
