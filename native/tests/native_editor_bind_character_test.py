"""Bind a first cooked, skinned runtime asset to a real editor project."""
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from native_editor_doorless_play_test import stage
from native_character_revision_test import glb_variant


def renderable_rig(raw):
    # Existing weight-test fixture is legal without normals but the authored
    # character rendering contract needs normals. Extend it, not the source.
    magic, version, _, json_size, json_tag = struct.unpack_from("<4sIIII", raw)
    data = json.loads(raw[20:20+json_size])
    bin_size, bin_tag = struct.unpack_from("<II", raw, 20+json_size)
    payload = raw[28+json_size:]
    assert len(payload) == bin_size
    normal_view = len(data["bufferViews"])
    normal_accessor = len(data["accessors"])
    # Face the fixed overhead verification camera and overlap the edge of
    # the environment so the original runtime adds non-clear pixels.
    position = data["accessors"][data["meshes"][0]["primitives"][0]["attributes"]["POSITION"]]
    view = data["bufferViews"][position["bufferView"]]
    offset = view.get("byteOffset", 0) + position.get("byteOffset", 0)
    payload = bytearray(payload)
    struct.pack_into("<9f",payload,offset,0,0,0, 1,0,0, 0,0,-1)
    position.update(min=[0,0,-1], max=[1,0,0])
    normals = struct.pack("<9f", *([0, 1, 0]*3))
    data["bufferViews"].append({"buffer": 0, "byteOffset": len(payload), "byteLength": len(normals)})
    data["accessors"].append({"bufferView": normal_view, "componentType": 5126, "count": 3, "type": "VEC3"})
    for primitive in data["meshes"][0]["primitives"]:
        primitive["attributes"]["NORMAL"] = normal_accessor
    payload += normals
    data["buffers"][0]["byteLength"] = len(payload)
    body = json.dumps(data, separators=(",", ":")).encode()
    body += b" " * (-len(body)%4)
    return (struct.pack("<4sIIII", magic, version, 28+len(body)+len(payload), len(body), json_tag) + body
            + struct.pack("<II", len(payload), bin_tag) + payload)


def add_character(project, name, payload, file_name="rigged.glb", digest=None):
    folder = project.parent / "characters"
    folder.mkdir(exist_ok=True)
    asset = folder / f"{name}.asset.json"
    if payload is not None:
        (folder / file_name).write_bytes(payload)
    asset.write_text(json.dumps({
        "asset": {"id": f"fate.fixture.{name}", "type": "CharacterAsset", "version": "1.0.0"},
        "runtime": {"format": "glb", "entry": file_name, "sha256": digest or hashlib.sha256(payload).hexdigest()},
        "license": {"id": "MIT", "redistribution": True},
        "compatibility": {"engine": ">=0.1.0", "fate_asset_protocol": ">=0.1 <0.2"},
        "dependencies": [],
    }))
    return asset.relative_to(project.parent).as_posix()


def main():
    driver, runtime, source = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="fate-bind-character-") as tmp:
        root = Path(tmp)
        project, recipe = stage(root, source)
        # Remove the moving player camera for the repeatable overhead image
        # comparison. The ordinary doorless Play test covers player input.
        authored = json.loads(recipe.read_bytes())
        del authored["player_spawn_meters"]
        recipe.write_text(json.dumps(authored))
        before_project, before_recipe = project.read_bytes(), recipe.read_bytes()
        basic_rig = (project.parent / "skinned_triangle.glb").read_bytes()
        rig = renderable_rig(basic_rig)
        no_normals = add_character(project,"without-normals",basic_rig,"without-normals.glb")
        valid = add_character(project, "rigged", rig)
        missing = add_character(project, "missing", None, "missing.glb", "0"*64)
        changed = add_character(project, "changed", rig + b"X", "changed.glb", hashlib.sha256(rig).hexdigest())
        static = add_character(project, "static", (project.parent / "navigation_ring.glb").read_bytes(), "static.glb")
        def run(*args):
            p = subprocess.run(args, cwd=root, capture_output=True, text=True, timeout=35)
            print(p.stdout + p.stderr, end="")
            assert p.returncode == 0, (p.returncode, args, p.stdout + p.stderr)
            return p.stdout

        def reject(manifest, mode, diagnostic=None):
            output = run(driver, project, manifest, mode)
            if diagnostic:
                assert diagnostic in output, output
            assert project.read_bytes() == before_project + (b"\n" if mode=="stale-project" else b"")
            assert recipe.read_bytes() == before_recipe + (b"\n" if mode=="stale-recipe" else b"")
            if mode=="stale-project":
                project.write_bytes(before_project)
            if mode=="stale-recipe":
                recipe.write_bytes(before_recipe)

        reject(valid, "dirty", "saved Project")
        reject(valid, "stale-project", "changed on disk")
        reject(valid, "stale-recipe", "changed on disk")
        reject(valid, "nonfinite")
        reject("navigation.asset.json", "wrong-type", "Choose a cooked CharacterAsset")
        reject(project.parent / valid, "absolute", "relative")
        reject(missing, "missing", "missing.glb")
        reject(changed, "tampered", "checksum mismatch")
        reject(static, "no-skeleton", "Unsupported")
        reject(no_normals, "no-normals", "must supply nonzero vertex normals")
        reject(valid, "renderer-refuses", "simulated renderer refusal")
        env_manifest = project.parent / "navigation.asset.json"
        original_env = env_manifest.read_bytes()
        updated_env = json.loads(original_env)
        revised_glb = glb_variant((project.parent / "navigation_ring.glb").read_bytes(),
                                  lambda data: data["asset"].update(generator="replacement fixture"))
        (project.parent / "replacement.glb").write_bytes(revised_glb)
        updated_env["runtime"].update(entry="replacement.glb", sha256=hashlib.sha256(revised_glb).hexdigest())
        (project.parent / "replacement.asset.json").write_text(json.dumps(updated_env))
        reject(valid, "drift-environment", "environment changed on disk")
        env_manifest.write_bytes(original_env)

        def pixels():
            output = run(runtime, "--smoke-project-headless", project)
            match = re.search(r"8 runtime frames, (\d+) non-clear pixels", output)
            assert match, output
            return int(match[1])

        empty_actor_pixels = pixels()
        run(driver, project, valid, "success")
        assert recipe.read_bytes() == before_recipe
        actual = json.loads(project.read_bytes())
        original = json.loads(before_project)
        assert actual.pop("character") == {
            "asset_manifest": valid, "position_meters": [2.125, 1.0, 0.25], "binding": "scene",
        }
        assert actual == original
        bound = project.read_bytes()
        assert "saved Project" in run(driver, project, changed, "existing")
        assert project.read_bytes() == bound and recipe.read_bytes() == before_recipe
        actor_pixels = pixels()
        assert actor_pixels > empty_actor_pixels, (empty_actor_pixels, actor_pixels)
        print(f"Actual doorless Vulkan runtime: {actor_pixels - empty_actor_pixels} additional occupied pixels with the bound rig.")

        from native_peer_authoring_test import exercise
        exercise(driver, project, recipe, root, source, rig)

        with_spawn = json.loads(before_recipe)
        with_spawn["player_spawn_meters"]=[4.75,0.05,0.45]
        player_recipe = json.dumps(with_spawn).encode()
        recipe.write_bytes(player_recipe)
        for reason, message in (("dirty","Set and save"),("stale-project","changed on disk"),
                                ("stale-recipe","changed on disk"),("renderer-refuses","simulated renderer refusal")):
            assert message in run(driver,project,valid,f"player-{reason}")
            assert project.read_bytes()==bound+(b"\n" if reason=="stale-project" else b"")
            assert recipe.read_bytes()==player_recipe+(b"\n" if reason=="stale-recipe" else b"")
            project.write_bytes(bound)
            recipe.write_bytes(player_recipe)
        unspawned = json.loads(player_recipe)
        unspawned.pop("player_spawn_meters",None)
        recipe.write_text(json.dumps(unspawned))
        assert "Set and save" in run(driver,project,valid,"player-no-spawn")
        assert project.read_bytes()==bound and json.loads(recipe.read_bytes())==unspawned
        recipe.write_bytes(player_recipe)
        routed = json.loads(bound)
        routed["character"]["route_goal_meters"]=[3,0,0]
        project.write_text(json.dumps(routed))
        assert "already has a route" in run(driver,project,valid,"player-routed")
        assert json.loads(project.read_bytes())==routed and recipe.read_bytes()==player_recipe
        project.write_bytes(bound)
        run(driver,project,valid,"player-success")
        player_doc = json.loads(bound)
        player_doc["character"].update(binding="player",position_meters=[0,0,0])
        saved = project.read_bytes()
        assert json.loads(saved)==player_doc and recipe.read_bytes()==player_recipe
        assert "saved scene character" in run(driver,project,valid,"player-repeat")
        assert project.read_bytes()==saved and recipe.read_bytes()==player_recipe

        def motion(name, node, keys):
            path=project.parent/name
            path.write_text(json.dumps({"version":1,"duration_seconds":1,"tracks":[
                {"node":node,"rotation_xyzw":keys}]}))
            return path
        rest=[[0,0,0,0,1]]
        stepping=rest+[[0.5,0,0,0.3826834324,0.9238795325]]
        idle=motion("idle.motion.json","Root",rest)
        air=motion("air.motion.json","Child",rest)
        move=motion("move.motion.json","Child",stepping)
        no_bone=motion("wrong-skeleton.motion.json","Unrelated",stepping)
        dup=motion("bad-keys.motion.json","Child",[[0,0,0,0,1],[0,0,0,0,1]])
        outside=project.parent.parent/"outside.motion.json"
        outside.write_bytes(move.read_bytes())
        for clip,reason,diagnostic in (
                ("../outside.motion.json","outside","inside the Project"),
                (str(move),"absolute","Project-relative"),
                (no_bone.name,"mismatch","must resolve uniquely"),
                (dup.name,"bad-keys","strictly increasing within the native float32 duration"),
                (move.name,"invalid-speed","out of bounds"),
                (move.name,"refuse-preview","simulated preview refusal")):
            assert diagnostic in run(driver,project,clip,"motion-"+reason)
            assert project.read_bytes()==saved and recipe.read_bytes()==player_recipe
        assert "motion set saved and reopened" in run(driver,project,move.name,"motion-success")
        data=json.loads(project.read_bytes())
        cooked=data["character"].pop("locomotion")
        assert data==player_doc and recipe.read_bytes()==player_recipe
        assert abs(cooked["move_speed_mps"]-2.2)<1e-6 and abs(cooked["blend_seconds"]-0.15)<1e-6
        for role,clip in (("idle",idle),("move",move),("air",air)):
            assert cooked[role]=={"path":clip.name,"sha256":hashlib.sha256(clip.read_bytes()).hexdigest()}
        saved_with_clips=project.read_bytes()
        # A signed but malformed project must fail CHECK-PROJECT, not merely
        # fail later while the editor or native window initializes Ozz.
        # 1/120 and its IEEE float value are distinct JSON doubles but equal
        # native key times. Keep the original successful project untouched.
        malformed={
            "float32-collapse": ([
                {"node":"Child","rotation_xyzw":[[0,0,0,0,1],
                    [0.008333333333333333,0,0,0,1],[0.008333333767950535,0,0,0,1]]}
            ], "strictly increasing within the native float32 duration"),
            "negative": ([{"node":"Child","rotation_xyzw":[[-0.01,0,0,0,1]]}], "strictly increasing within the native float32 duration"),
            "beyond-duration": ([{"node":"Child","rotation_xyzw":[[1.01,0,0,0,1]]}], "strictly increasing within the native float32 duration"),
            "descending": ([{"node":"Child","rotation_xyzw":[[0.5,0,0,0,1],[0.4,0,0,0,1]]}], "strictly increasing within the native float32 duration"),
            "nonunit": ([{"node":"Child","rotation_xyzw":[[0,0,0,0,0]]}], "finite unit quaternion"),
            "duplicate-track": ([{"node":"Child","rotation_xyzw":rest},
                {"node":"Child","rotation_xyzw":rest}], "Duplicate native character motion track"),
        }
        for label,(tracks,message) in malformed.items():
            bad=project.parent/(label+".motion.json")
            bad.write_text(json.dumps({"version":1,"duration_seconds":1,"tracks":tracks}))
            bad_descriptor=project.with_name(label+".project.json")
            candidate=json.loads(saved_with_clips)
            candidate["character"]["locomotion"]["move"]={"path":bad.name,"sha256":hashlib.sha256(bad.read_bytes()).hexdigest()}
            bad_descriptor.write_text(json.dumps(candidate))
            attempt=subprocess.run([runtime,"--check-project",bad_descriptor],cwd=root,capture_output=True,text=True,timeout=35)
            assert attempt.returncode!=0 and message in attempt.stdout+attempt.stderr, (label,attempt.returncode,attempt.stdout+attempt.stderr)
            assert "GPU bootstrap" not in attempt.stdout+attempt.stderr
            assert project.read_bytes()==saved_with_clips and recipe.read_bytes()==player_recipe
        # A valid signed descriptor still loads, including the exact terminal key.
        valid_boundary=motion("float32-valid.motion.json","Child",[[0,0,0,0,1],[0.008333333767950535,0,0,0,1],[1,0,0,0,1]])
        candidate=json.loads(saved_with_clips)
        candidate["character"]["locomotion"]["move"]={"path":valid_boundary.name,"sha256":hashlib.sha256(valid_boundary.read_bytes()).hexdigest()}
        good_descriptor=project.with_name("valid-boundary.project.json")
        good_descriptor.write_text(json.dumps(candidate))
        run(runtime,"--check-project",good_descriptor)
        assert project.read_bytes()==saved_with_clips and recipe.read_bytes()==player_recipe
        assert "must resolve uniquely" in run(driver,project,no_bone.name,"motion-failed-replacement")
        assert project.read_bytes()==saved_with_clips and recipe.read_bytes()==player_recipe


if __name__ == "__main__":
    main()
