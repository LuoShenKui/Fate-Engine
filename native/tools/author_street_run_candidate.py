#!/usr/bin/env python3
"""Use a pinned CC0 retargeted rotation clip as continuous native Move.

Unlike a brief Sprint action, this loops while Jolt controls the root. Existing
walk contact windows are deliberately not applied to a different motion.
The source's original keys are preserved, extending only a one-tick loop
transition where the original angular step is no larger than an authored step.
"""
import argparse,hashlib,json,math
from pathlib import Path
PIN={
    "run-anime":"5ec95efad18efcfd4c3a86d539a95a3d64ea35953b70d54ba866f97a3b9ac230",
    "run-female":"f0ed19316ccb67c7a1764b2fb4b16ffad60098e5797e548a4c35d96ab8822cce",
    "jog":"70810c0ad1d061e40daf2fbbcff23006e436af9c3ff33e40b81ac30777973416"}
def digest(raw):return hashlib.sha256(raw).hexdigest()
def angle(a,b):return 2*math.degrees(math.acos(min(1.,abs(sum(x*y for x,y in zip(a,b))))))
def write(p,d):p.write_text(json.dumps(d,indent=2,ensure_ascii=False)+"\n")
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("project",type=Path);p.add_argument("clip",type=Path)
    p.add_argument("kind",choices=PIN);p.add_argument("--speed",type=float,default=3.)
    p.add_argument("--inertia",type=float,default=.12);a=p.parse_args()
    if not 2.2<=a.speed<=3.6 or not 0<=a.inertia<=1:p.error("Unexpected demo speed or inertia")
    raw=a.clip.read_bytes()
    if digest(raw)!=PIN[a.kind]:p.error("Retargeted clip is not the pinned source")
    d=json.loads(raw);duration=d["duration_seconds"];tracks=d["tracks"]
    stats=[]
    for t in tracks:
        keys=t["rotation_xyzw"];start,end=keys[0],keys[-1]
        if start[0]!=0 or (len(keys)>1 and abs(end[0]-duration)>1e-5):p.error("Animated track must have complete endpoint keys")
        seam=angle(start[1:],end[1:])
        peak=max((angle(a[1:],b[1:]) for a,b in zip(keys,keys[1:])),default=0)
        if seam>1 and seam>peak+1e-4:p.error("Closing transition exceeds source's largest sampled step")
        stats.append(dict(node=t["node"],seam_before_deg=seam,max_authored_step_deg=peak))
    repair=max(s["seam_before_deg"] for s in stats)>1
    if repair:
        d["duration_seconds"]=duration+1/24
        for t in tracks:
            k=t["rotation_xyzw"];first=k[0][1:]
            if len(k)==1:continue # constant tracks remain exact
            # Quaternion sign is equivalent; keep interpolation shortest path.
            last=k[-1][1:]
            q=first if sum(x*y for x,y in zip(first,last))>=0 else [-x for x in first]
            k.append([d["duration_seconds"],*q])
    project=a.project.resolve();root=project.parent
    base=json.loads(project.read_bytes())
    stem=f"shino-{a.kind}-loop.motion.json";out=root/stem
    proposal=root/f"run-review-{a.kind}.project.json"
    if out.exists() or proposal.exists():p.error("Never overwrite an existing authoring candidate")
    out.write_text(json.dumps(d,separators=(",",":"))+"\n")
    settings=base["character"]["locomotion"]
    settings["move"]={"path":stem,"sha256":digest(out.read_bytes())}
    settings["move_speed_mps"]=a.speed
    settings["player_speed_mps"]=a.speed
    # The earlier walk contact phase/stride belongs to a different clip.
    settings.pop("walk_support",None);settings.pop("walk_cycle_meters",None)
    base["character"]["secondary_spring_root_motion_scale"]=a.inertia
    write(proposal,base)
    write(root/f"run-review-{a.kind}-receipt.json",dict(source_sha256=PIN[a.kind],loop_sha256=digest(out.read_bytes()),
         source_duration_seconds=duration,loop_duration_seconds=d["duration_seconds"],source_keys_preserved=True,
         extended_one_authored_tick=repair,loop_seam_deg=max(angle(t["rotation_xyzw"][0][1:],t["rotation_xyzw"][-1][1:]) for t in tracks),
         tracks=stats,move_speed_mps=a.speed,sprint_unchanged=True,walk_support_removed_for_reauthoring=True,visual_acceptance=False))
    print(proposal)
if __name__=="__main__":main()
