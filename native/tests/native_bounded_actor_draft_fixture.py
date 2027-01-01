#!/usr/bin/env python3
"""Actual saved V1 editor transaction -> V2 candidate; independent test reviewer."""
import copy
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from native_project_v2_physical_fixture import PIN, sha, read, dump, inventory

def main(repo, exe, source):
    assert sha(source) == PIN
    original_inventory = inventory(source.parent)
    stage_spec = importlib.util.spec_from_file_location("native_stage", repo/"native/stage_native_project.py")
    stage = importlib.util.module_from_spec(stage_spec)
    stage_spec.loader.exec_module(stage)
    collector = stage.Closure(source.parent, owner_internal_original=True)
    entry = collector.collect(source)
    deps = {k.as_posix():v for k,v in collector.inputs.items() if k != entry}
    original = read(source)
    recipe = read(source.parent/original["recipe"])
    with tempfile.TemporaryDirectory(prefix="fate-native-bounded-draft-") as directory:
        parent = Path(directory).resolve()
        root = parent/"saved-v1"
        for name, expected in collector.inputs.items():
            out = root/name
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source.parent/name, out)
            assert sha(out) == expected
        opened = root/entry
        # Arbitrary neighbor isn't an input and must not leak into a draft.
        (root/"unconsumed-sentinel.txt").write_text("not a dependency")
        before = inventory(root)
        def run(*args):
            r = subprocess.run([str(exe), *map(str,args)], capture_output=True,text=True,timeout=150)
            assert r.returncode == 0,(r.returncode,r.stdout,r.stderr)
            return r.stdout.strip()
        dest = parent/"candidate"
        assert run("negatives",opened,dest)
        assert inventory(root) == before and not dest.exists()
        for n in range(1,5):
            candidate, source_sha, count = run("create",opened,dest,n).split()
            path = dest/"bounded.draft.project.json"
            # Candidate identity is not review. This separate test process
            # independently reads the authored bytes and explicitly authorizes them.
            independently_reviewed = sha(path)
            assert independently_reviewed == candidate and source_sha == PIN and int(count) == len(deps)
            assert inventory(dest) == {**deps,path.name:independently_reviewed}
            doc = read(path)
            assert doc["profile"] == "humanoid-routed-physical-cpu-bounded" and doc["version"] == 2
            assert {k:doc[k] for k in ("recipe","brick_lockfile","asset_manifest","fidelity")} == {k:original[k] for k in ("recipe","brick_lockfile","asset_manifest","fidelity")}
            primary = copy.deepcopy(original["character"])
            offset = primary.pop("position_meters")
            assert primary.pop("binding") == "player"
            primary["asset_manifest_sha256"] = deps[primary["asset_manifest"]]
            primary["placement"] = {"kind":"player","world_spawn_meters":recipe["player_spawn_meters"],"model_offset_meters":offset,"heading":"recipe-spawn-facing"}
            assert doc["character"] == primary and doc["dependency_sha256"] == deps
            assert [r["id"] for r in doc["additional_actors"]] == ["beta","alpha","gamma"][:n-1]
            placements = {"beta":([-8,-.1,-1.4],[-10.8,-.1,-1.4]),"alpha":([-4,-.1,1.4],[-6.8,-.1,1.4]),"gamma":([7,-.1,-1.4],[7,-.1,1.2])}
            for row in doc["additional_actors"]:
                peer = copy.deepcopy(primary)
                peer["locomotion"].pop("player_speed_mps")
                peer["placement"] = row["character"]["placement"]
                start, goal = placements[row["id"]]
                assert peer["placement"]["kind"] == "routed" and peer["placement"]["heading"] == "route-derived"
                assert all(abs(a-b)<1e-6 for a,b in zip(peer["placement"]["start_meters"],start,strict=True))
                assert all(abs(a-b)<1e-6 for a,b in zip(peer["placement"]["goal_meters"],goal,strict=True))
                assert row["character"] == peer and row["support_sole_material"] == "Fate_BaseBody_Neutral"
            import json
            audited = json.loads(run("review",path,independently_reviewed,n))
            assert audited["dependency_sha256"] == deps and audited["closure_verified"] and audited["recast_route_checked"]
            assert not audited["jolt_executed"] and not audited["render_executed"] and not audited["production_admitted"]
            assert set(audited["actors"]) == {"primary",*["beta","alpha","gamma"][:n-1]}
            assert inventory(root) == before and inventory(dest) == {**deps,path.name:independently_reviewed}
            if n == 4:
                # Independent reviewed opener must fail after a same-size dependency drift.
                dep = dest/doc["recipe"]
                original_bytes = dep.read_bytes(); changed_bytes = original_bytes.replace(b" ",b"\t",1)
                assert changed_bytes != original_bytes and len(changed_bytes) == len(original_bytes)
                dep.write_bytes(changed_bytes)
                rejected = subprocess.run([str(exe),"review",str(path),independently_reviewed,str(n)],capture_output=True,text=True,timeout=150)
                assert rejected.returncode != 0 and "dependency digest mismatch" in rejected.stderr,rejected.stderr
                dep.write_bytes(original_bytes)
                assert inventory(dest) == {**deps,path.name:independently_reviewed}
            shutil.rmtree(dest)
        # Actual permissive V1 parser may accept unknown/duplicate source
        # metadata; the conversion must not silently drop or reinterpret it.
        trial = copy.deepcopy(original);trial["future_draft_feature"] = True
        dump(opened,trial);changed = inventory(root)
        assert run("unsupported",opened,dest) == ""
        assert inventory(root) == changed and not dest.exists()
        raw = source.read_text(encoding="utf-8")
        opened.write_text(raw.replace('"version": 1,','"version": 1, "version": 1,',1))
        changed = inventory(root)
        assert run("duplicate-json",opened,dest) == ""
        assert inventory(root) == changed and not dest.exists()
        assert inventory(source.parent) == original_inventory
    print("Actual clean V1 -> bounded unreviewed draft counts1–4, separate exact reviewed decoder, source/closure preserved; no runtime/production admission")

if __name__ == "__main__":
    main(*(Path(a).resolve() for a in sys.argv[1:]))
