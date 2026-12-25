"""Opt-in: same CC0 Walk through the native authoring path for two real rigs."""
import copy
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

from native_editor_doorless_play_test import stage

def run(*args, cwd=None, env=None):
    result = subprocess.run(args, cwd=cwd, env=env, capture_output=True, text=True, timeout=100)
    for line in result.stdout.splitlines():
        if not line.startswith(("Sole,", "Support,", "Gait,")):
            print(line)
    print(result.stderr, end="")
    assert result.returncode == 0, (result.returncode, args)
    return result.stdout

def surface_trace(runtime, project, actor):
    baseline = json.loads(project.read_bytes())
    trace = []
    shoes = {"shino": "F00_001_01_Shoes_01_CLOTH", "fumiriya": "M00_001_01_Shoes_01_CLOTH"}[actor]
    for hz in (0, 12):
        candidate = copy.deepcopy(baseline)
        candidate["character"]["presentation_pose_hz"] = hz
        path = project.with_name(f"sole-{hz}.project.json")
        path.write_text(json.dumps(candidate))
        result = run(runtime, "--smoke-project-headless", path,
                     env=dict(os.environ, FATE_NATIVE_SMOKE_SOLE_TRACE="1", FATE_NATIVE_SMOKE_SOLE_MATERIAL=shoes))
        assert "168 runtime frames" in result, result[-1000:]
        lines = [line.removeprefix("Sole,") for line in result.splitlines() if line.startswith("Sole,")]
        if destination := os.getenv("FATE_NATIVE_SOLE_EVIDENCE_DIR"):
            out = Path(destination)
            out.mkdir(parents=True, exist_ok=True)
            (out / f"{actor}-{hz}.csv").write_text(
                "frame,published,grounded,speed,yaw,root_x,root_y,root_z,"
                "left_heel_x,left_heel_y,left_heel_z,left_toe_x,left_toe_y,left_toe_z,"
                "right_heel_x,right_heel_y,right_heel_z,right_toe_x,right_toe_y,right_toe_z\n"
                + "\n".join(lines) + "\n")
        rows = [tuple(map(float, line.split(","))) for line in lines]
        assert len(rows) == 168 and all(len(r) == 20 for r in rows)
        assert all(all(math.isfinite(x) for x in row) for row in rows)
        assert [row[0] for row in rows] == list(range(168))
        assert all(row[2] == 1 and abs(row[6]) < .02 for row in rows[12:]), "Fixture must stay on flat ground from movement onset"
        steady = rows[26:144]  # Skip startup transition (blending + first pose hold).
        assert all(2.15 < r[3] < 2.25 for r in steady)
        assert steady[0][5] - steady[-1][5] > 4
        for a, b in zip(steady, steady[1:]):
            dx, dz = b[5] - a[5], b[7] - a[7]
            # Both pinned VRM 0.x rigs use model -Z. Compare the
            # actual rendered facing against measured movement, not input.
            forward_x, forward_z = math.sin(b[4]), -math.cos(b[4])
            assert (forward_x * dx + forward_z * dz) / math.hypot(dx, dz) > .99999, (
                actor, hz, b[0], "mirrored rendered heading")
        assert all(row[3] < .01 for row in rows[150:])
        if hz == 0:
            assert all(row[1] == 1 for row in rows)
        else:
            assert 30 <= sum(row[1] for row in rows) <= 36
        for offset, marker in zip((8, 11, 14, 17), ("L-heel", "L-toe", "R-heel", "R-toe")):
            world = [r[offset:offset + 3] for r in steady]
            assert max(p[1] for p in world) - min(p[1] for p in world) > .015, (actor, marker, hz)
            near_floor = held_near = 0
            slips = []
            for i, (a, b) in enumerate(zip(steady, steady[1:])):
                p, q = world[i:i + 2]
                xz = math.hypot(q[0] - p[0], q[2] - p[2])
                if b[1] == 0:
                    # While the display pose is held, soles drift exactly with the independent root.
                    assert abs((q[0]-p[0]) - (b[5]-a[5])) < 2e-5
                    assert abs((q[2]-p[2]) - (b[7]-a[7])) < 2e-5
                # Proximity proxy only: we do not have authored stance phases or foot collision.
                if abs(p[1]) <= .025 and abs(q[1]) <= .025:
                    near_floor += 1
                    held_near += b[1] == 0
                    slips.append(xz * 1000)
            p95 = sorted(slips)[math.ceil(.95 * len(slips)) - 1] if slips else math.nan
            print(f"{actor} {hz or 'continuous'} {marker}: near-floor-steps={near_floor}, "
                  f"held-near={held_near}, p95-xz-mm-per-step={p95:.2f}, "
                  f"min/floor-mm={min(p[1] for p in world)*1000:.2f}, "
                  f"max/floor-mm={max(p[1] for p in world)*1000:.2f}")
        trace.append(rows)
    # Compare actual recorded root/grounding/yaw per tick, not an inferred path.
    assert [r[2:8] for r in trace[0]] == [r[2:8] for r in trace[1]]

def foot_contact_markers(model):
    import struct
    raw = model.read_bytes()
    size, kind = struct.unpack_from("<II", raw, 12)
    assert raw[:4] == b"glTF" and kind == 0x4e4f534a
    gltf = json.loads(raw[20:20 + size])
    humanoid = {x["bone"]: x["node"] for x in gltf["extensions"]["VRM"]["humanoid"]["humanBones"]}
    markers = {}
    for side, window in (("left", [.24, .36, .02]), ("right", [.74, .87, .02])):
        markers[side] = {
            "nodes": [gltf["nodes"][humanoid[side + role]]["name"] for role in ("UpperLeg", "LowerLeg", "Foot")],
            "phase": window,
            "max_correction_m": .08,
        }
    return markers


def support_trace(runtime, project, model, actor, held_mode=False, reverse=False, stagger=None):
    markers = foot_contact_markers(model)
    # Verification-only marker windows for the pinned test clip, not a
    # production claim about the full stance or every retargeted motion.
    shoes = {"shino": "F00_001_01_Shoes_01_CLOTH", "fumiriya": "M00_001_01_Shoes_01_CLOTH"}[actor]
    env = dict(os.environ, FATE_NATIVE_SMOKE_SOLE_TRACE="1", FATE_NATIVE_SMOKE_SOLE_MATERIAL=shoes)
    asset = json.loads(project.read_bytes())
    invalid = copy.deepcopy(asset)
    bad_markers = copy.deepcopy(markers)
    bad_markers["left"]["nodes"].reverse()
    invalid["character"]["locomotion"]["walk_support"] = bad_markers
    bad_path = project.with_name("support-invalid.project.json")
    bad_path.write_text(json.dumps(invalid))
    failure = subprocess.run([runtime, "--check-project", bad_path], capture_output=True, text=True, timeout=30)
    assert failure.returncode and "Walk support has an invalid chain" in failure.stderr, failure.stderr

    summary=[]
    if held_mode:
        env.update(FATE_NATIVE_SMOKE_GAIT_PHASE="1",FATE_NATIVE_SMOKE_GAIT_REVERSE=str(int(reverse)),
                   FATE_NATIVE_SMOKE_GAIT_STAGGER=str(int(reverse if stagger is None else stagger)))
        baseline_profile=asset["character"]["locomotion"]
        baseline_profile["walk_cycle_meters"]={"shino":1.22,"fumiriya":1.50}[actor]
    for hz in ((12,) if held_mode else (0,12)):
        controls = []
        support = {}
        captured = []
        for enabled in (False, True):
            candidate = copy.deepcopy(asset)
            candidate["character"]["presentation_pose_hz"] = hz
            if enabled:
                candidate["character"]["locomotion"]["walk_support"] = markers
            path = project.with_name(f"support-{hz}-{enabled}.project.json")
            path.write_text(json.dumps(candidate))
            recipe=project.parent / asset["recipe"]
            original_recipe=recipe.read_bytes()
            try:
                if reverse:
                    reversed_recipe=json.loads(original_recipe)
                    reversed_recipe["player_spawn_meters"][0]=.41
                    recipe.write_text(json.dumps(reversed_recipe))
                result = run(runtime, "--smoke-project-headless", path, env=env)
            finally:
                if reverse:
                    recipe.write_bytes(original_recipe)
            assert "168 runtime frames" in result
            lines = [line for line in result.splitlines() if line.startswith(("Sole,", "Support,"))]
            captured.append(lines)
            rows = [tuple(map(float, line.split(",")[1:])) for line in lines if line.startswith("Sole,")]
            assert len(rows) == 168 and all(len(r) == 20 and all(map(math.isfinite, r)) for r in rows)
            if enabled:
                support = {int(row[0]): row[1:] for row in
                           (tuple(map(float, line.split(",")[1:])) for line in lines if line.startswith("Support,"))}
                assert len(support) >= 160
            controls.append(rows)
        off, on = controls
        if held_mode:
            steady=off[28:144]
            assert all(r[2]==1 and abs(r[6])<.02 and abs(r[3]-2.2)<.05 for r in steady)
            assert (1 if reverse else -1)*(steady[-1][5]-steady[0][5])>4
        assert [a[:8] for a in off] == [b[:8] for b in on], (actor, hz, "root, heading or cadence changed")
        changes = [[], []]
        moved_while_held = [0, 0]
        for a, b in zip(off, on):
            tick = int(a[0])
            phase, eligible, left, right, release_left, release_right = support.get(tick, (0,)*6)
            for side, active in enumerate((left, right)):
                base = 8 + 6 * side
                release = (release_left, release_right)[side]
                assert not release or (active and hz == 12 and not a[1] and eligible)
                if not active:
                    assert a[base:base+6] == b[base:base+6], (actor, hz, tick, side, "disabled geometry changed")
                    continue
                assert eligible and (release or markers[("left","right")[side]]["phase"][0] <= phase < markers[("left","right")[side]]["phase"][1])
                distance = math.dist(a[base+3:base+6],b[base+3:base+6])
                changes[side].append(distance)
                if not a[1] and distance > .001:
                    moved_while_held[side] += 1
        if destination := os.getenv("FATE_NATIVE_SUPPORT_EVIDENCE_DIR"):
            out = Path(destination) / ("held" if held_mode else "ordinary")
            out.mkdir(parents=True, exist_ok=True)
            for label, lines in zip(("off", "on"), captured):
                route=("-reverse" if reverse else "-forward") if held_mode else ""
                if held_mode and stagger is not None: route+=f"-start{int(stagger)}"
                (out / f"{actor}-{hz}-{label}{route}.csv").write_text("\n".join(lines) + "\n")
        for side, samples in zip(("left","right"), changes):
            assert len(samples) >= 3 and max(samples) > .01, (actor, hz, side, len(samples), samples)
            print(f"{actor} {hz or 'continuous'} {side} support: {len(samples)} corrected frames,"
                  f" max toe displacement {max(samples)*1000:.2f} mm; inactive geometry unchanged")
        if hz == 12:
            assert min(moved_while_held) > 0, (actor, moved_while_held)
        if held_mode:
            for side in range(2):
                lo,hi,fade=markers[("left","right")[side]]["phase"]
                core={frame for frame,(phase,eligible,*_) in support.items()
                      if eligible and lo+fade<=phase<=hi-fade}
                samples=[frame for frame in core if frame-1 in core and on[frame][1]==0]
                assert samples, (actor,side,reverse,"no sample coverage")
                toe=11+6*side
                def motion_steps(rows):
                    return [1000*math.hypot(rows[i][toe]-rows[i-1][toe],
                            rows[i][toe+2]-rows[i-1][toe+2]) for i in samples]
                height=max(abs(on[i][toe+1]-off[i][toe+1]) for i in samples)
                assert all(not support[i][4+side] for i in core)
                transition = [
                    i for i in range(1,len(on)) if not on[i][1]
                    and (support.get(i,(0,)*6)[2+side] or support.get(i-1,(0,)*6)[2+side])
                    and not (i in core and i-1 in core)]
                assert transition
                def peak(rows):
                    return max(1000*math.hypot(rows[i][toe]-rows[i-1][toe],
                               rows[i][toe+2]-rows[i-1][toe+2]) for i in transition)
                releases=sum(int(v[4+side]) for v in support.values())
                # Bridge only when uncorrected held travel exceeds the
                # release speed budget. A harmless unbridged exit remains
                # valid; aggregate mandatory branch coverage across starts
                # below, retaining the original route and transition cap.
                # Includes the first uncorrected frame after release. This is a
                # held-frame engineering gate, not an artistic threshold.
                assert peak(on)<=65, (actor,side,reverse,"held transition exceeds 65mm",peak(on))
                print(f"{actor} {side} reverse={reverse} {len(transition)} held transition steps;"
                      f" peak {peak(off):.2f} -> {peak(on):.2f} mm; releases={releases}")
                summary.append((motion_steps(off),motion_steps(on),height,releases))
    return summary


def held_support_trace(runtime, project, model, actor):
    # A second heading with a deliberately staggered first stance increases
    # observed coverage while retaining the same marker windows and gates.
    forward=support_trace(runtime,project,model,actor,held_mode=True)
    reverse=support_trace(runtime,project,model,actor,held_mode=True,reverse=True)
    # Retain both historical routes, and additionally exercise the other
    # deterministic exposure start for a heading when one leg never needs
    # release bridging. Require both legs' release branch in each heading.
    extra=[]
    for heading,primary in ((False,forward),(True,reverse)):
        if any(v[3]==0 for v in primary):
            other=support_trace(runtime,project,model,actor,held_mode=True,reverse=heading,stagger=not heading)
            assert all(a[3]+b[3]>0 for a,b in zip(primary,other)), (actor,heading,"no release coverage across both starts")
            extra.append(other)
    for side,(f,r) in enumerate(zip(forward,reverse)):
        base=sorted(f[0]+r[0])
        candidate=sorted(f[1]+r[1])
        height=max(f[2],r[2])
        n=len(base)
        assert n>=4
        p,q=base[n//2],candidate[n//2]
        print(f"{actor} {side} {n} held-only core stability steps: "
              f"{p:.2f} -> {q:.2f} mm; vertical delta {height*1000:.2f} mm")
        assert q<=.5*p and height<=.015, (actor,side,p,q,height)
        if extra:
            base_all=sorted(base+[v for pair in extra for v in pair[side][0]])
            candidate_all=sorted(candidate+[v for pair in extra for v in pair[side][1]])
            height_all=max([height]+[pair[side][2] for pair in extra])
            assert candidate_all[len(candidate_all)//2]<=.5*base_all[len(base_all)//2] and height_all<=.015, (actor,side,"extra phase")


def stride_trace(runtime, project, actor):
    # Derived from the uncalibrated fixture's model-local toe travel within
    # the independently inspected support windows; not global rig defaults.
    stride = {"shino": 1.22, "fumiriya": 1.50}[actor]
    shoes = {"shino": "F00_001_01_Shoes_01_CLOTH", "fumiriya": "M00_001_01_Shoes_01_CLOTH"}[actor]
    env = dict(os.environ, FATE_NATIVE_SMOKE_SOLE_TRACE="1", FATE_NATIVE_SMOKE_SOLE_MATERIAL=shoes,
               FATE_NATIVE_SMOKE_GAIT_PHASE="1")
    asset = json.loads(project.read_bytes())
    recipe = project.parent / asset["recipe"]
    original_recipe = recipe.read_bytes()
    for hz in (0, 12):
        root_reference = {}
        median_reference = None
        for calibrated in (False, True):
            candidate = copy.deepcopy(asset)
            candidate["character"]["presentation_pose_hz"] = hz
            if calibrated:
                candidate["character"]["locomotion"]["walk_cycle_meters"] = stride
            samples = [[],[]]
            for reverse in ((False,True) if hz==0 else (False,)):
                path = project.with_name(f"walk-stride-{hz}-{calibrated}-{reverse}.project.json")
                path.write_text(json.dumps(candidate))
                try:
                    if reverse:
                        reversed_recipe=json.loads(original_recipe)
                        reversed_recipe["player_spawn_meters"][0]=.41
                        recipe.write_text(json.dumps(reversed_recipe))
                    result=run(runtime, "--smoke-project-headless", path,
                        env=dict(env,FATE_NATIVE_SMOKE_GAIT_REVERSE="1" if reverse else "0"))
                finally:
                    if reverse:
                        recipe.write_bytes(original_recipe)
                assert "168 runtime frames" in result
                lines = [line for line in result.splitlines() if line.startswith(("Sole,", "Gait,"))]
                if destination := os.getenv("FATE_NATIVE_STRIDE_EVIDENCE_DIR"):
                    out = Path(destination)
                    out.mkdir(parents=True, exist_ok=True)
                    (out / f"{actor}-{hz}-{calibrated}-{reverse}.csv").write_text("\n".join(lines)+"\n")
                rows = [tuple(map(float,line.split(",")[1:])) for line in lines if line.startswith("Sole,")]
                phase = {int(x[0]): x[1:] for x in (tuple(map(float,line.split(",")[1:])) for line in
                    lines if line.startswith("Gait,"))}
                assert len(rows) == len(phase) == 168
                steady=rows[26:144]
                assert all(r[2]==1 and abs(r[6])<.02 and abs(r[3]-2.2)<.05 for r in steady)
                delta=steady[-1][5]-steady[0][5]
                assert (1 if reverse else -1)*delta>4, (actor,reverse,delta)
                root = [r[:8] for r in rows]
                if reverse in root_reference:
                    assert root == root_reference[reverse]
                root_reference[reverse] = root
                for side, (index,low,high) in enumerate(((11,.26,.34),(17,.76,.85))):
                    for i in range(1,len(rows)):
                        ph,weight,moving = phase[i]
                        prev,pweight,pmoving = phase[i-1]
                        if not (moving and pmoving and min(weight,pweight)>=.95 and rows[i][2] and
                                low<=ph<=high and low<=prev<=high):
                            continue
                        a,b=rows[i-1],rows[i]
                        samples[side].append(1000*math.hypot(b[index]-a[index],b[index+2]-a[index+2]))
            medians = []
            for name, steps in zip(("L","R"),samples):
                if hz==0:
                    assert len(steps)>=8, (actor, calibrated, name, len(steps))
                mid=sorted(steps)[len(steps)//2] if steps else float("nan")
                medians.append(mid)
                print(f"{actor} {hz or 'continuous'} {name} calibrated={calibrated}:"
                      f" {len(steps)} in-window steps, median {mid:.2f} mm")
            if hz==0 and calibrated:
                assert all(a<=.75*b for a,b in zip(medians,median_reference)), (actor, medians, median_reference)
            median_reference=medians

def main():
    sole_mode = len(sys.argv) == 10 and sys.argv[-1] == "--sole-trace"
    support_mode = len(sys.argv) == 10 and sys.argv[-1] == "--support-trace"
    stride_mode = len(sys.argv) == 10 and sys.argv[-1] == "--stride-trace"
    held_mode = len(sys.argv) == 10 and sys.argv[-1] == "--held-support-trace"
    driver, runtime, source, shino, fumiriya, walk_source, decoder, baseline = [
        Path(arg).resolve() for arg in sys.argv[1:9]]
    tools = source / "tools/native_motion"
    sys.path.insert(0, str(tools))
    from retarget_mesh2motion_walk import FUMIRIYA_SHA, read_pinned, resolve_target, validate_custom_target
    rig, _ = read_pinned(fumiriya, FUMIRIYA_SHA)
    roles = resolve_target(rig)
    for fault in ("missing", "duplicate", "alias", "ambiguous"):
        bad = copy.deepcopy(rig)
        entries = bad["extensions"]["VRM"]["humanoid"]["humanBones"]
        head = next(x for x in entries if x["bone"] == "head")
        if fault == "missing":
            entries.remove(head)
        elif fault == "duplicate":
            entries.append(dict(head))
        elif fault == "alias":
            head["node"] = roles["pelvis"]
        else:
            bad["nodes"].append(dict(bad["nodes"][head["node"]]))
        try:
            resolve_target(bad)
        except ValueError:
            pass
        else:
            raise AssertionError(f"Accepted invalid mapping: {fault}")
    print("VRM mapping rejected missing, duplicate, aliased and ambiguous bindings.")
    poses = []
    with tempfile.TemporaryDirectory(prefix="fate-motion-reuse-") as tmp:
        root = Path(tmp)
        custom_digest = None
        if len(sys.argv) == 9:
            # Same valid skinned VRM with a changed production node name. This
            # digest is intentionally absent from the pinned converter table.
            custom = copy.deepcopy(rig)
            foot = roles["foot_l"]
            custom["nodes"][roles["clavicle_l"]]["name"] = "Fate_Custom_Left_Shoulder"
            for fault in ("scale", "cycle", "wrong parent"):
                rejected = copy.deepcopy(custom)
                if fault == "scale":
                    rejected["nodes"][foot]["scale"] = [-1, 1, 1]
                elif fault == "cycle":
                    rejected["nodes"][roles["pelvis"]]["children"].append(roles["pelvis"])
                else:
                    rejected["nodes"][roles["calf_l"]]["children"].remove(foot)
                    rejected["nodes"][roles["head"]].setdefault("children", []).append(foot)
                try:
                    validate_custom_target(rejected)
                except ValueError:
                    pass
                else:
                    raise AssertionError(f"Accepted unsupported target: {fault}")
            model_json = json.dumps(custom, separators=(",", ":")).encode()
            model_json += b" " * (-len(model_json) % 4)
            raw = fumiriya.read_bytes()
            chunk = raw[20 + struct.unpack_from("<I", raw, 12)[0]:]
            new_bytes = struct.pack("<4sIII4s", b"glTF", 2, 20+len(model_json)+len(chunk),
                                    len(model_json), b"JSON") + model_json + chunk
            fumiriya = root / "custom-fumiriya.vrm"
            fumiriya.write_bytes(new_bytes)
            custom_digest = hashlib.sha256(new_bytes).hexdigest()
            print("Custom target guard rejected scale, cycle and misplaced ankle.")
        for actor, model in (("shino", shino), ("fumiriya", fumiriya)):
            author = root / actor
            project, recipe = stage(author, source)
            saved_recipe = recipe.read_bytes()
            input_path = root / (actor + ".vrm")
            shutil.copyfile(model, input_path)
            run(driver, project, input_path, "raw-retarget")
            input_path.unlink()
            run(driver, project, model, "player-success")
            walk = project.parent / "same-source-walk.motion.json"
            mode = ("--target", actor)
            if actor == "fumiriya" and custom_digest:
                denied = subprocess.run([sys.executable, "-B", tools / "retarget_mesh2motion_walk.py",
                    walk_source, model, decoder, walk, "--target-sha256", FUMIRIYA_SHA],
                    capture_output=True, text=True, timeout=30)
                assert denied.returncode == 2 and "fingerprint mismatch" in denied.stderr and not walk.exists()
                mode = ("--target-sha256", custom_digest)
            run(sys.executable, "-B", tools / "retarget_mesh2motion_walk.py", walk_source, model, decoder, walk, *mode)
            if actor == "shino":
                assert walk.read_bytes() == baseline.read_bytes()
            else:
                assert walk.read_bytes() != baseline.read_bytes()
                if custom_digest:
                    assert any(t["node"] == "Fate_Custom_Left_Shoulder" for t in json.loads(walk.read_bytes())["tracks"])
            # Constant acceptance poses, not production idle or airborne clips.
            moved = json.loads(walk.read_bytes())
            idle = moved["tracks"][0]
            constant = {"version": 1, "duration_seconds": 1, "tracks": [
                {"node": idle["node"], "rotation_xyzw": [idle["rotation_xyzw"][0]]}]}
            for role in ("idle", "air"):
                (project.parent / (role + ".motion.json")).write_text(json.dumps(constant))
            assert run(driver, project, walk.name, "inspect-motion-paths").splitlines() == ["unbound"]
            run(driver, project, walk.name, "motion-retarget")
            assert run(driver, project, walk.name, "inspect-motion-paths").splitlines() == [
                "idle.motion.json", walk.name, "air.motion.json", "sprint="]
            report = run(driver, project, walk.name, "inspect-retarget")
            poses.append(re.findall(r"node=(\d+) max-pose-delta=", report))
            assert len(poses[-1]) == 7
            assert recipe.read_bytes() == saved_recipe
            if stride_mode:
                stride_trace(runtime, project, actor)
                continue
            if held_mode:
                held_support_trace(runtime,project,model,actor)
                continue
            if support_mode:
                support_trace(runtime, project, model, actor)
                continue
            if sole_mode:
                surface_trace(runtime, project, actor)
                continue
            descriptor = json.loads(project.read_bytes())
            descriptor["character"]["locomotion"]["walk_cycle_meters"] = 2.45
            contacts = foot_contact_markers(model)
            descriptor["character"]["locomotion"]["walk_support"] = contacts
            project.write_text(json.dumps(descriptor))
            same_walk = project.parent / "same-motion-new-path.motion.json"
            shutil.copyfile(walk, same_walk)
            run(driver, project, same_walk.name, "motion-retarget")
            preserved = json.loads(project.read_bytes())["character"]["locomotion"]
            assert preserved["walk_cycle_meters"] == 2.45
            assert preserved["walk_support"] == contacts
            assert preserved["move"]["path"] == same_walk.name
            assert run(driver, project, same_walk.name, "inspect-motion-paths").splitlines() == [
                "idle.motion.json", same_walk.name, "air.motion.json", "sprint="]
            different_walk = project.parent / "different-walk.motion.json"
            different_walk.write_bytes(walk.read_bytes() + b"\n")
            saved_project = project.read_bytes()
            refused = run(driver, project, different_walk.name, "motion-invalid-authored-move")
            assert "Clear the authored walk stride, foot contacts and visual height before replacing the Move clip." in refused
            assert project.read_bytes() == saved_project and recipe.read_bytes() == saved_recipe
            assert "different frame for an unsaved placement" in run(runtime, "--smoke-editor-play", project)
            bundle = root / (actor + "-release")
            run(sys.executable, "-B", source / "native/stage_native_project.py",
                "--root", author, "--project", project, "--runtime", runtime,
                "--kernel", runtime.with_name("fate_world_kernel" + runtime.suffix),
                "--output", bundle, "--verify")
            shifted = bundle.rename(root / (actor + "-relocated"))
            author.rename(root / (actor + "-offline"))
            packaged = shifted / "bin" / runtime.name
            run(packaged, "--check-bundle", cwd=root)
            runtime_project = shifted / json.loads((shifted / "bundle.json").read_bytes())["project"]
            assert "8 runtime frames" in run(packaged, "--smoke-project-headless", runtime_project, cwd=root)
    assert poses[0] != poses[1], "Test must demonstrate different node indices"

if __name__ == "__main__":
    main()
