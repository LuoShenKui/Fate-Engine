"""Verify native orbit PNG and manifest equivalence from relocated bundles."""
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys

from native_look_capture_test import capture


def run(arguments, expected=True):
    result=subprocess.run([str(s) for s in arguments],text=True,capture_output=True,timeout=60)
    assert (result.returncode==0)==expected,result.stdout+result.stderr
    return result


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_json(file):
    return json.loads(file.read_bytes())


def orbit(binary, project, destination):
    run([binary,"--capture-look-orbit",project,destination])
    evidence_path=destination/"look-review.json"
    data=read_json(evidence_path)
    assert data["schema"]=="fate.native.look-review.v1"
    assert data["capture_mode"]=="actor_orbit" and data["renderer"]=="Vulkan offscreen"
    assert data["anchor_node"]=="J_Bip_C_Head"
    assert data["orbit_azimuth_degrees"]==[-60,-45,0,45,60]
    authored=read_json(project)
    asset=read_json(project.parent/authored["character"]["asset_manifest"])
    actor_file=project.parent/asset["runtime"]["entry"]
    assert data["character_sha256"]==sha(actor_file.read_bytes())==asset["runtime"]["sha256"]
    material=authored["character"]["material_profile"]
    assert data["material_sha256"]==sha((project.parent/material["path"]).read_bytes())==material["sha256"]
    assert data["recipe_sha256"]==sha((project.parent/authored["recipe"]).read_bytes())
    scene_manifest=project.parent/authored["asset_manifest"]
    scene=read_json(scene_manifest)
    scene_hash=scene["runtime"]["sha256"]
    assert data["scene_sha256"]==sha((scene_manifest.parent/scene["runtime"]["entry"]).read_bytes())==scene_hash
    motion=authored["character"]["motion"]
    clip=project.parent/motion["path"]
    assert data["pose"]["kind"]=="sampled_sequence"
    assert data["pose"]["motion_sha256"]==sha(clip.read_bytes())==motion["sha256"]
    duration=read_json(clip)["duration_seconds"]
    assert len(data["pose"]["seconds"])==2
    assert all(abs(a-b)<1e-6 for a,b in zip(data["pose"]["seconds"],(duration*0.12,duration*0.56)))
    styles={}
    for ref in authored["fidelity"]["presets"]:
        preset=project.parent/ref["path"]
        look=read_json(preset)
        styles[look["id"]]=sha(preset.read_bytes()),sha((preset.parent/look["ramp"]).read_bytes())
    assert len(data["images"])==len(styles)*10
    frames={}
    for image in data["images"]:
        png=(destination/image["file"]).read_bytes()
        assert png.startswith(b"\x89PNG\r\n\x1a\n") and b"sRGB" in png
        assert list(struct.unpack(">II",png[16:24]))==image["pixels"]==[640,480]
        assert sha(png)==image["sha256"] and len(image["linear_rgba_sha256"])==64
        angle=image["azimuth_degrees"]
        assert angle in data["orbit_azimuth_degrees"] and image["camera"]==f"orbit-{angle}"
        assert (image["preset_sha256"],image["ramp_sha256"])==styles[image["profile"]]
        assert image["pose_seconds"]==data["pose"]["seconds"][image["frame"]]
        target,eye=image["camera_target"],image["camera_eye"]
        heading=math.radians(angle)
        assert abs(eye[0]-target[0]-0.79*math.sin(heading))<1e-6
        assert abs(eye[2]-target[2]+0.79*math.cos(heading))<1e-6  # Original VRM 0 negative-Z front.
        key=image["profile"],image["frame"],angle
        assert key not in frames
        frames[key]=(image["sha256"],image["linear_rgba_sha256"],tuple(eye),tuple(target))
    expected={ (style,frame,angle) for style in styles for frame in (0,1) for angle in (-60,-45,0,45,60) }
    assert frames.keys()==expected
    return data,frames


def main():
    runtime,kernel,staging,source,baseline,corrected=map(Path,sys.argv[1:])
    packer=source/"native"/"stage_native_project.py"
    def stage(project,folder):
        loc=staging/folder
        run([sys.executable,packer,"--root",staging,"--project",project,"--runtime",runtime,
             "--kernel",kernel,"--output",loc,"--verify"])
        bundle=read_json(loc/"bundle.json")
        return loc/"bin"/"fate_native_room",loc/bundle["project"]
    base_exec,base_project=stage(baseline,"base-bundle")
    tuned_exec,tuned_project=stage(corrected,"tuned-bundle")
    base,base_frames=orbit(base_exec,base_project,staging/"base-png")
    tuned,tuned_frames=orbit(tuned_exec,tuned_project,staging/"tuned-png")
    repeat,repeated=orbit(tuned_exec,tuned_project,staging/"tuned-repeat-png")
    assert repeat==tuned and tuned_frames==repeated
    assert (staging/"tuned-png/look-review.json").read_bytes()==(staging/"tuned-repeat-png/look-review.json").read_bytes()
    for member in ("scene_sha256","recipe_sha256","character_sha256","pose","anchor_node"):
        assert base[member]==tuned[member]
    assert base["material_sha256"]!=tuned["material_sha256"]
    for key in base_frames:
        assert base_frames[key][2:]==tuned_frames[key][2:]
    changed={key for key in base_frames if base_frames[key][:2]!=tuned_frames[key][:2]}
    assert not any(angle==0 for _,_,angle in changed)
    assert {(style,frame) for style,frame,angle in changed if angle<0}=={(s,i) for s,i,a in base_frames if a==0}
    assert {(style,frame) for style,frame,angle in changed if angle>0}=={(s,i) for s,i,a in base_frames if a==0}
    missing=tuned_project.with_name("orbit-without-motion.project.json")
    edited=read_json(tuned_project)
    del edited["character"]["motion"]
    missing.write_text(json.dumps(edited),encoding="utf-8")
    no_motion=staging/"no-motion-png"
    error=run([tuned_exec,"--capture-look-orbit",missing,no_motion],expected=False)
    assert "needs a declared and verified standalone Ozz motion" in error.stderr and not no_motion.exists()
    missing.unlink()
    replay=run([tuned_exec,"--capture-look-orbit",tuned_project,staging/"tuned-png"],expected=False)
    assert "requires a new output directory" in replay.stderr
    # The two existing entry points retain their already consumed layouts.
    capture(base_exec,base_project,staging/"old-six")
    capture(base_exec,base_project,staging/"old-eighteen",motion_sequence=True)
    print(f"Relocated orbit review: {len(tuned_frames)} matched PNG; {len(changed)} side views changed, "
          "all six front frames identical, corrected replay and receipt identical; legacy six/eighteen preserved.")


if __name__=="__main__":
    main()
