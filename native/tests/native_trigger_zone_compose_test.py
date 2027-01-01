"""Real native scene composition of existing Door + two reusable TriggerZones."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

test, runtime, source = (Path(x).resolve() for x in sys.argv[1:4])
headless = len(sys.argv) == 5 and sys.argv[4] == "--headless"
scheduler_fixture = Path(sys.argv[5]).resolve() if len(sys.argv) in (6, 7, 8, 9) and sys.argv[4] == "--scheduler" else None
capture = Path(sys.argv[7]).absolute() if len(sys.argv) == 8 and sys.argv[6] == "--capture" and scheduler_fixture is not None else None
grade = len(sys.argv) in (7,9) and sys.argv[6] == "--grade" and scheduler_fixture is not None
grade_capture = Path(sys.argv[8]).absolute() if len(sys.argv) == 9 and grade and sys.argv[7] == "--capture" else None
if len(sys.argv) == 9 and grade_capture is None: raise ValueError("expected --scheduler SOURCE --grade --capture NEW_DIRECTORY")
controlled_receiver = len(sys.argv) == 7 and sys.argv[6] == "--controlled-door-receiver" and scheduler_fixture is not None
static_shadow = len(sys.argv) == 7 and sys.argv[6] == "--static-shadow" and scheduler_fixture is not None
actor_cast = len(sys.argv) == 7 and sys.argv[6] in ("--actor-cast", "--actor-cast-visibility", "--actor-cast-full-moods", "--actor-cast-full-moods-causal-partial", "--actor-cast-direct-sunset", "--actor-cast-direct-dramatic") and scheduler_fixture is not None
supersample = len(sys.argv) == 7 and sys.argv[6] in ("--supersample-base", "--supersample-sunset", "--supersample-dramatic") and scheduler_fixture is not None
if len(sys.argv) == 7 and not (grade or static_shadow or actor_cast or supersample or controlled_receiver): raise ValueError("expected --scheduler SOURCE --grade")
if len(sys.argv) == 8 and capture is None: raise ValueError("expected --scheduler SOURCE --capture NEW_DIRECTORY")

def invoke(*args):
    result=subprocess.run(args, capture_output=True, text=True, timeout=600 if supersample else 300 if grade or static_shadow or actor_cast or controlled_receiver else 90)
    print(result.stdout+result.stderr, end="")
    assert result.returncode==0,(args,result.returncode,result.stdout,result.stderr)
    return result.stdout

with tempfile.TemporaryDirectory(prefix="fate-trigger-compose-") as name:
    root=Path(name)
    fixtures=root/"native/fixtures"
    shutil.copytree(source/"native/fixtures",fixtures)
    ramp=root/"style/profiles/anime"
    ramp.mkdir(parents=True)
    shutil.copy2(source/"style/profiles/anime/programmable-cel-v1.json",ramp)
    for pkg in ("door","trigger_zone"):
        dest=root/"systems/brick/packages"/pkg
        dest.mkdir(parents=True)
        shutil.copy2(source/"systems/brick/packages"/pkg/"manifest.json",dest)
    lock=fixtures/"navigation.brick.lock.json"
    package=json.loads(lock.read_text())
    manifest=root/"systems/brick/packages/trigger_zone/manifest.json"
    data=json.loads(manifest.read_text())
    package["packages"].append({
        "package":data["id"],"version":data["version"],"source":{"type":"dir","uri":"file://../../systems/brick/packages/trigger_zone"},
        "checksum":"sha256:"+hashlib.sha256(manifest.read_bytes()).hexdigest(),
        "license":data["license"],"compat":{"engine":data["engine_compat"],"contract":data["contract_version"]}
    })
    lock.write_text(json.dumps(package))
    project=fixtures/"navigation.project.json"
    recipe=fixtures/"navigation.recipe.json"
    authored=json.loads(recipe.read_text())
    if scheduler_fixture is not None:
        # Exact previously validated two-tick physical Door setup and real
        # signed event links. Extend only the leave boundary beyond the
        # panel so the moving capsule can close it without intersecting.
        authored["player_spawn_meters"]=[5.25,.05,.88]
        authored["steps"][0]["position_meters"]=[1.,0,2.4]
        if controlled_receiver:
            # Dynamic world layout requires every actual authored Door to
            # have a stable name. Only this new disposable technical fixture
            # assigns the otherwise historical anonymous locked Door a name.
            authored["steps"][0]["instance_id"]="receiver_anchor_door"
        authored["steps"] += [
            {"brick":"door","instance_id":"side_door","position_meters":[4.5,0,1.35],"params":{"locked":False}},
            {"brick":"trigger_zone","instance_id":"zone_ui","position_meters":[5.25,.5,1.25],"half_extents_meters":[.5,1,.55],"params":{"enabled":True}},
        ]
        authored["params"]={"event_links":[{"from":"zone_ui","to":"side_door","event":edge,"action":"Interact"} for edge in ("OnEnter","OnLeave")]}
        recipe.write_text(json.dumps(authored))
        invoke(test,scheduler_fixture,project,*(["--grade","--capture",grade_capture] if grade_capture is not None else [capture] if capture is not None else ["--grade"] if grade else ["--static-shadow"] if static_shadow else [sys.argv[6]] if actor_cast or supersample or controlled_receiver else []))
        sys.exit(0)
    authored["steps"] += [
        {"brick":"trigger_zone","instance_id":"zone_a","position_meters":[5.25,.5,.95],"half_extents_meters":[.4,1,.35],"params":{}},
        {"brick":"trigger_zone","instance_id":"zone_b","position_meters":[5.25,.5,1.05],"half_extents_meters":[.4,1,.45],"params":{"enabled":True}},
    ]
    for mutate in (
        lambda d:d["steps"][2].update(instance_id="zone_a"),
        lambda d:d["steps"][1].update(instance_id="Bad"),
        lambda d:d["steps"][1].update(half_extents_meters=[0,1,1]),
        lambda d:d["steps"][1].update(params={"occupied":True}),
        lambda d:d["steps"][1].update(params={"enabled":"yes"}),
        lambda d:d.pop("player_spawn_meters"),
        lambda d:d["steps"][1].pop("position_meters"),
    ):
        broken=json.loads(json.dumps(authored));mutate(broken);recipe.write_text(json.dumps(broken))
        invoke(test,project,"--reject")
    trigger_only=json.loads(json.dumps(authored));trigger_only["steps"]=trigger_only["steps"][1:]
    recipe.write_text(json.dumps(trigger_only))
    invoke(test,project,"--check-trigger-only")
    # Optional actual prior kernel regression; do not replace installed tools.
    if legacy:=os.getenv("FATE_TRIGGER_LEGACY_KERNEL"):
        old=root/"legacy-kernel"
        old.mkdir()
        isolated=old/test.name
        shutil.copy2(test,isolated)
        shutil.copy2(legacy,old/("fate_world_kernel"+test.suffix))
        result=subprocess.run([isolated,project,"--check-trigger-only"],capture_output=True,text=True,timeout=30)
        assert result.returncode!=0 and "World Kernel did not establish the authored trigger layout" in result.stderr
        print("Actual old Rust kernel rejected rather than dropping authored trigger state.")
    recipe.write_text(json.dumps(authored))
    saved=recipe.read_bytes()
    invoke(test,project,root/"trigger.save.json")
    assert recipe.read_bytes()==saved
    if headless:
        def verify_edges(log):
            edges=[tuple(row.split(",")[1:3]) for row in log.splitlines() if row.startswith("NativeTriggerZone,")]
            assert edges==[("zone_a","enter"),("zone_b","enter"),("zone_a","leave"),("zone_b","leave")],edges
            assert "GPU smoke test submitted" in log

        verify_edges(invoke(runtime,"--smoke-project-headless",project))
        assert recipe.read_bytes()==saved
        bundle=root/"portable-zone"
        kernel=runtime.with_name("fate_world_kernel"+runtime.suffix)
        invoke(sys.executable,"-I",source/"native/stage_native_project.py","--root",root,
               "--project",project,"--runtime",runtime,"--kernel",kernel,"--output",bundle,"--verify")
        moved=bundle.rename(root/"relocated trigger game")
        packaged=moved/"bin"/("fate_native_room"+runtime.suffix)
        verify_edges(invoke(packaged,"--smoke-bundle-headless"))
        assert recipe.read_bytes()==saved
        print("Actual native player and relocated package published the same authored trigger edges without a new scene or demo script.")

    # Independently test actual Jolt + authoritative Rust action state and
    # cold checkpoint, not just the player log or editor serializer.
    bound=json.loads(json.dumps(authored))
    bound["steps"]=[bound["steps"][0],
        {"brick":"door","instance_id":"side_door","position_meters":[5.7,0,1.35],"params":{"locked":False}},
        {"brick":"trigger_zone","instance_id":"zone_ui","position_meters":[5.25,.5,1.35],"half_extents_meters":[.5,1,.45],"params":{"enabled":True}}]
    bound["params"]={"event_links":[{"from":"zone_ui","to":"side_door","event":edge,"action":"Interact"} for edge in ("OnEnter","OnLeave")]}
    recipe.write_text(json.dumps(bound))
    invoke(test,project,"--check-bound",root/"bound.save.json")

    # Exact first-tick collider timing: player begins just in front of an
    # otherwise blocking Door; the same real signed floor/shape is used for
    # the closed baseline and the callback-driven two-tick batch.
    two_ticks=json.loads(json.dumps(bound))
    two_ticks["player_spawn_meters"]=[5.25,.05,.88]
    two_ticks["steps"][0]["position_meters"]=[1.0,0,2.4]
    two_ticks["steps"][1]["position_meters"]=[4.5,0,1.35]
    two_ticks["steps"][2]["position_meters"]=[5.25,.5,.95]
    two_ticks["steps"][2]["half_extents_meters"]=[.5,1,.4]
    two_ticks["params"]["event_links"]=two_ticks["params"]["event_links"][:1]
    recipe.write_text(json.dumps(two_ticks))
    invoke(test,project,"--check-bound-two-ticks")
