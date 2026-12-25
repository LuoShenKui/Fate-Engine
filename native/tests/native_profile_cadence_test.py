#!/usr/bin/env python3
"""Publication validator; synthetic rows exercise schema, not timing."""
import copy
import importlib.util
from pathlib import Path
p=Path(__file__).resolve().parents[1]/"tools"/"profile_native_street.py"
spec=importlib.util.spec_from_file_location("profile_native_street",p)
tool=importlib.util.module_from_spec(spec);spec.loader.exec_module(tool)
fixed=[{"pose_publication":i%5==0} for i in range(168)]
assert tool.verify_publications({"character":{"presentation_pose_hz":12}},[],fixed)==(34,[])
assert tool.verify_publications({"character":{"presentation_pose_hz":0}},[],[{"pose_publication":True}]*168)==(168,[])
document={"character":{"presentation_pose_hz_by_state":{"idle":12,"move":30,"air":24,"sprint":30}},
          "additional_actors":[{"id":"npc","character":{"route_goal_meters":[1,0,1],"presentation_pose_hz":24}}]}
rows=[];metrics=[]
for i in range(168):
    state=1 if i<150 else 0
    hz=30 if state else 12
    publish=i%2==0 if state else i%5==0
    npc=(i*24//60)!=((i-1)*24//60)
    metrics.append({"pose_publication":publish})
    rows.extend((f"StreetAdaptivePose,{i},{hz},{state},{int(publish)},0",f"AdditionalActorExposure,{i},{int(npc)},24"))
assert tool.verify_publications(document,rows,metrics)==(79,[{"id":"npc","authored_hz":24,"publications":67}])
def reject(doc,lines,flags):
    try:tool.verify_publications(doc,lines,flags)
    except ValueError:return
    raise AssertionError("Malformed authored publication accepted")
changed=copy.deepcopy(metrics);changed[1]["pose_publication"]=True;reject(document,rows,changed)
reject(document,rows[1:],metrics)
changed=rows.copy();changed[0]="StreetAdaptivePose,0,12,1,1,0";reject(document,changed,metrics)
changed=rows.copy();changed[1]="AdditionalActorExposure,0,1,30";reject(document,changed,metrics)
changed=copy.deepcopy(document);changed["additional_actors"][0]["character"]["presentation_pose_hz"]=True;reject(changed,rows,metrics)
reject({"character":{"presentation_pose_hz":12}},[],[{"pose_publication":True}]*168)
print("Fixed, continuous, adaptive and independent actor publication validation passed; six negatives rejected.")
# Independent percentile/duplicate GPU checks on deterministic schema fixture.
raw=[]
for i in range(168):
    raw.append({"frame_wall_ms":10.,"physics_ms":1.,"actor_prepare_ms":2.,
                "render_submit_ms":1.,"frame_wait_ms":5.,"render_thread_ms":None,
                "gpu_ms":6.,"gpu_frame":i//2})
summary={name:{"samples":138,"median_ms":value,"p95_ms":value}
         for name,value in (("frame_wall",10.),("physics",1.),("actor_prepare",2.),("render_submit",1.),("frame_wait",5.))}
summary["render_thread"]={"samples":0,"median_ms":None,"p95_ms":None}
summary["gpu_delayed_unique"]={"samples":69,"median_ms":6.,"p95_ms":6.}
assert tool.verify_timing_summary(raw,summary)
bad=copy.deepcopy(summary);bad["gpu_delayed_unique"]["samples"]=138
try:tool.verify_timing_summary(raw,bad)
except ValueError:pass
else:raise AssertionError("Duplicate GPU timing was accepted")
bad=copy.deepcopy(summary);bad["actor_prepare"]["p95_ms"]=1.
try:tool.verify_timing_summary(raw,bad)
except ValueError:pass
else:raise AssertionError("Fabricated percentile accepted")
print("Independent percentile and delayed GPU-count recomputation passed; two false summaries rejected.")
for i,r in enumerate(raw):r["pose_publication"]=metrics[i]["pose_publication"]
groups=tool.prepare_by_publication(raw,rows,[{"id":"npc"}])
assert sum(g["samples"] for g in groups.values())==138 and all(g["p95_ms"]==2. for g in groups.values())
print("Combined prepare grouped by actual per-role exposure; all warm-up-excluded rows counted.")
