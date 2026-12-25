#!/usr/bin/env python3
"""Real moving A/B proof for the local posed actor shadow, independent of scene lighting."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw
from review_street_morph_sequence import W, H, COUNT, curve
from verify_garden_canopy import hashes, replay


def contract(root):
    before,after=(root/name for name in ("fit-sunny-shadow","fit-actor-shadow"))
    a,b=map(hashes,(before,after))
    if a.keys()!=b.keys():
        raise ValueError("Actor cast must not add assets or replace the rig")
    old,new=[json.loads((p/"fate.project.json").read_bytes()) for p in (before,after)]
    expected={"fate.project.json"}
    for prior,candidate in zip(old["fidelity"]["presets"],new["fidelity"]["presets"],strict=True):
        name=prior["path"]
        if name!=candidate["path"] or prior["sha256"]!=a[name] or candidate["sha256"]!=b[name]:
            raise ValueError("Signed preset mismatch")
        expected.add(name)
        prior["sha256"]=candidate["sha256"]
        p,q=[json.loads((variant/name).read_bytes()) for variant in (before,after)]
        actor=q["scene_shadows"].pop("actor_cast")
        if actor is not True or p!=q:
            raise ValueError("Only the actor cast switch may differ")
    if old!=new or {i for i in a if a[i]!=b[i]}!=expected:
        raise ValueError("Role lighting, assets, Recipe, skeleton, or movement changed")
    return len(a)-len(expected)


def cache_trace(root,course,variant,sole,actor_on):
    log=(root/"proof"/f"{variant}-{course}.log").read_text()
    trace=[list(map(int,x.split(",")[1:])) for x in log.splitlines() if x.startswith("StreetActorShadow,")]
    if len(trace)!=168 or any(row[:3]!=[i,int(actor_on),1] for i,row in enumerate(trace)):
        raise ValueError("Expected one static map, and the local map present only when requested")
    if not actor_on:
        if any(row[3]!=0 for row in trace):
            raise ValueError("Disabled actor casting still built a map")
        return {"static_builds":1,"actor_builds":0}
    if trace[0][3]!=1:
        raise ValueError("The first actual actor frame did not publish a map")
    root_held=quiet_held=probe_extra=0
    diagnostic_frame=None
    if course=="sprint" and "Native sprint pose: publications=" in log:
        # The existing sprint regression deliberately publishes the authored
        # pose, a walk-control pose, and the authored pose again on the
        # first sprint publication to verify pose-only pixels and restore.
        # These are three different submissions at one logical frame, not
        # camera-triggered cache invalidation. Identify it independently
        # from the actual accepted high-speed published-pose trace.
        peak=max(float(r[3]) for r in sole)
        diagnostic_frame=next((int(r[0]) for r in sole if r[1]=="1" and float(r[3])>peak*.9),None)
    for i,(x,y) in enumerate(zip(trace,trace[1:]),1):
        delta=y[3]-x[3]
        if delta not in (0,1):
            if i!=diagnostic_frame or delta!=3 or probe_extra:
                raise ValueError("One ordinary frame built multiple actor maps; camera correction must not invalidate it")
            probe_extra=2
        current,prior=sole[i],sole[i-1]
        root_changed=current[4:8]!=prior[4:8]
        held=current[1]=="0"
        if root_changed and not delta:
            raise ValueError("Actor root moved without recasting its held silhouette")
        if held:
            if root_changed: root_held+=1
            else:
                if delta: raise ValueError("Held identical pose/root still recast the map")
                quiet_held+=1
    if root_held<20 or quiet_held<5:
        raise ValueError("Fixture must exercise moving and stationary held poses")
    return {"static_builds":1,"actor_builds":trace[-1][3],
            "held_pose_with_moving_root":root_held,"held_pose_reused":quiet_held,
            "explicit_sprint_pose_ab_extra_builds":probe_extra}


def compare(root,course,previous):
    before,after="fit-sunny-shadow","fit-actor-shadow"
    a,b=(replay(root,v,course,"proof") for v in (before,after))
    if a[2:]!=b[2:]:
        raise ValueError("Actor cast changed pose cadence, camera or physical trajectory")
    controls=cache_trace(root,course,before,a[2],False)
    cache=cache_trace(root,course,after,b[2],True)
    if previous:
        old=(previous/f"fit-sunny-shadow-{course}.log").read_text()
        current=(root/"proof"/f"{before}-{course}.log").read_text()
        select=lambda text:[row for row in text.splitlines() if row.startswith(("Sole,","StreetCamera,","StreetCameraMorphPixels,"))]
        if select(old)!=select(current):
            raise ValueError("Disabled actor casting did not restore the prior verified renderer's complete pixel/trajectory trace")
    counts=[];brighten=0
    lut=[curve(i) for i in range(256)]*3
    selection=(24,57,89,116)
    panel=Image.new("RGB",(W*len(selection),2*(H+23)),"#222222"); draw=ImageDraw.Draw(panel)
    with a[0].open("rb") as old,b[0].open("rb") as new:
        for off,on in zip(a[1],b[1],strict=True):
            frame,d0,_=off
            data=(old.read(W*H*4),new.read(W*H*4))
            if list(map(lambda x:sha256(x).hexdigest(),data))!=[d0,on[1]]:
                raise ValueError("Raw native image hash mismatch")
            imgs=tuple(Image.frombytes("RGBA",(W,H),d).convert("RGB") for d in data)
            diff=ImageChops.difference(*imgs)
            flags=diff.point(([0]+[255]*255)*3).split()
            mask=ImageChops.lighter(ImageChops.lighter(flags[0],flags[1]),flags[2])
            counts.append(mask.histogram()[255])
            bright=ImageChops.subtract(imgs[1],imgs[0]).split()
            brighten+=sum(sum(ch.histogram()[3:]) for ch in bright)
            if int(frame) in selection:
                x=W*selection.index(int(frame))
                for i,im in enumerate(imgs):
                    y=i*(H+23)
                    draw.text((x+10,y+4),f"{course} / {'actor cast off' if not i else 'actor cast on'} / frame {frame}",fill="white")
                    panel.paste(im.point(lut),(x,y+23))
        if old.read(1) or new.read(1):
            raise ValueError("Unexpected extra captures")
    if max(counts)<150 or sum(n>20 for n in counts)<20 or brighten>32:
        raise ValueError(f"Actor shadow missing or unexpected brightening ({max(counts)}, {brighten})")
    panel.save(root/"proof"/f"{course}-actor-cast-orbit.png")
    sprint_metrics=None
    if course=="sprint":
        summaries=[]
        for variant in (before,after):
            log=(root/"proof"/f"{variant}-{course}.log").read_text()
            line,=[r for r in log.splitlines() if r.startswith("Native player sprint:")]
            metrics={k:int(v) for k,v in (x.strip().split("=") for x in line.split(": ",1)[1].split(";"))}
            if (metrics.get("key-edges")!=1 or metrics.get("accepted")!=1 or metrics.get("cues")!=1 or
                metrics.get("effect-only pixels",0)<=0 or metrics.get("held",0)<=0):
                raise ValueError("Real sprint and smear must still execute, including held frames")
            summaries.append(metrics)
        # Counts of drawable/cadence events must be exact; silhouette
        # shading can change the effect-only pixel count without changing the event.
        if {k:v for k,v in summaries[0].items() if k!="effect-only pixels"}!={
            k:v for k,v in summaries[1].items() if k!="effect-only pixels"}:
            raise ValueError("Actor shadow changed physical sprint or effect cadence")
        sprint_metrics=summaries
    return {"frames":168,"pairs":COUNT,"orbit_degrees":round(a[4],3),
            "exact_pose_camera_physics":True,"previous_static_pixel_trace_exact":bool(previous),
            "cache_off":controls,"cache_on":cache,"min_changed_pixels":min(counts),
            "max_changed_pixels":max(counts),"frames_with_nontrivial_change":sum(n>20 for n in counts),
            "unexpected_brightened_channel_samples":brighten,"sprint_metrics":sprint_metrics}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("capture_root",type=Path)
    p.add_argument("--previous",type=Path,help="Previously verified static-only trace logs")
    p.add_argument("--sprint",action="store_true",help="Also verify actual accepted sprint and smear")
    a=p.parse_args()
    root=a.capture_root.resolve(strict=True)
    courses=("center","crossing","sprint") if a.sprint else ("center","crossing")
    result={"unchanged_source_files":contract(root),
            "routes":{course:compare(root,course,None if course=="sprint" else a.previous) for course in courses}}
    (root/"proof"/"actor-cast-motion-report.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))


if __name__=="__main__":
    main()
