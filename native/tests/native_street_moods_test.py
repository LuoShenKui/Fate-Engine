"""Cycle all four signed moods through real SDL event dispatch during an orbit."""
import os
import math
from pathlib import Path
import subprocess
import sys

def run(runtime,project,mode,sprint=False):
    env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
        FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
        FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-wide",FATE_NATIVE_SMOKE_STREET_MOODS=mode)
    if sprint: env["FATE_NATIVE_SMOKE_STREET_SPRINT"]="sprint"
    result=subprocess.run([runtime,"--smoke-project-headless",project],env=env,capture_output=True,text=True,timeout=90)
    if result.returncode:
        print(result.stdout[-10000:]); print(result.stderr)
        raise RuntimeError("native mood trace failed")
    return result.stdout.splitlines()

def main():
    runtime,project=[str(Path(p).resolve()) for p in sys.argv[1:3]]
    prefix=("StreetCamera,","Sole,")
    for sprint in (False,True):
        a=run(runtime,project,"control",sprint)
        b=run(runtime,project,"cycle",sprint)
        assert [l for l in a if l.startswith(prefix)]==[l for l in b if l.startswith(prefix)]
        camera=[l for l in b if l.startswith("StreetCamera,")]
        assert len(camera)==168,len(camera)
        def yaw(line):
            fields=line.split(",")
            eye=tuple(map(float,fields[3:6]));target=tuple(map(float,fields[6:9]))
            return math.atan2(eye[0]-target[0],eye[2]-target[2])
        bearings=[yaw(l) for l in camera]
        orbit=sum(abs(math.remainder(b-a,math.tau)) for a,b in zip(bearings,bearings[1:]))
        assert math.degrees(orbit)>=360,math.degrees(orbit)
        assert len([l for l in b if l.startswith("Sole,")])==168
        m=[tuple(map(int,l.split(",")[1:])) for l in b if l.startswith("StreetMood,")]
        base=[tuple(map(int,l.split(",")[1:])) for l in a if l.startswith("StreetMood,")]
        assert len(m)==len(base)==168
        assert [p for _,_,p in m]==[p for _,_,p in base]
        assert [i for _,i,_ in m]==[0 if f==0 or f>=129 else (f-1)//32+1 for f,_,_ in m]
        assert [l for l in b if l.startswith("Scene mood: ")]==[
            "Scene mood: sunny-afternoon","Scene mood: sunset-backlight","Scene mood: oppressive-overcast",
            "Scene mood: extreme-dramatic","Scene mood: base"]
        print(f"{'Sprint' if sprint else 'Walk'}: 168 frames, 4 paired moods + base, {math.degrees(orbit):.2f} degrees, exact camera/sole/exposure trace")
if __name__=="__main__":
    main()
