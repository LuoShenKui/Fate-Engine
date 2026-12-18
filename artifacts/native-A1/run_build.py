from pathlib import Path
import subprocess,json,os,time
out=Path('/private/tmp/fate-native-A1');tools=Path('/private/tmp/fate-room-1214/cache')
cmake=str(tools/'cmake/cmake/data/bin/cmake')
ninja=str(tools/'ninja/ninja-1.11.1.4.data/scripts/ninja')
os.environ.update(CARGO_NET_OFFLINE='true',MACOSX_DEPLOYMENT_TARGET='13.0')
commands=[
 ('configure',[cmake,'-S',str(out/'source/native'),'-B',str(out/'build'),'-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_MAKE_PROGRAM='+ninja,'-DFETCHCONTENT_FULLY_DISCONNECTED=ON',*json.loads((out/'overrides.json').read_text())]),
 ('build',[cmake,'--build',str(out/'build'),'--parallel','6']),
 ('ctest',[str(tools/'cmake/cmake/data/bin/ctest'),'--test-dir',str(out/'build'),'--output-on-failure']),
]
receipts=[]
for name,args in commands:
 start=time.monotonic()
 with (out/(name+'.log')).open('w') as log:r=subprocess.run(args,stdout=log,stderr=subprocess.STDOUT)
 receipts.append({'name':name,'argv':args,'exit':r.returncode,'seconds':round(time.monotonic()-start,2)})
 (out/'commands.json').write_text(json.dumps(receipts,indent=2))
 print(name,r.returncode,flush=True)
 if r.returncode:raise SystemExit(r.returncode)
