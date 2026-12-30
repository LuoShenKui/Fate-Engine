"""Stage old Door-only Project, install canonical TriggerZone via actual editor."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

test, source = (Path(x).resolve() for x in sys.argv[1:3])
ui = len(sys.argv) == 4 and sys.argv[3] == "--ui"
actions = len(sys.argv) == 4 and sys.argv[3] == "--actions"
actions_ui = len(sys.argv) == 4 and sys.argv[3] == "--actions-ui"

def invoke(*args):
    result=subprocess.run(args,capture_output=True,text=True,timeout=100)
    print(result.stdout+result.stderr,end="")
    assert result.returncode==0,(args,result.returncode,result.stdout,result.stderr)
    return result.stdout

with tempfile.TemporaryDirectory(prefix="fate-trigger-editor-") as name:
    root=Path(name)
    fixtures=root/"native/fixtures"
    shutil.copytree(source/"native/fixtures",fixtures)
    ramp=root/"style/profiles/anime"
    ramp.mkdir(parents=True)
    shutil.copy2(source/"style/profiles/anime/programmable-cel-v1.json",ramp)
    door=root/"systems/brick/packages/door"
    door.mkdir(parents=True)
    shutil.copy2(source/"systems/brick/packages/door/manifest.json",door)
    project=fixtures/"navigation.project.json"
    if actions or actions_ui:
        recipe=fixtures/"navigation.recipe.json"
        authored=json.loads(recipe.read_text())
        # The existing 132-frame smoke jumps at frame 12. Keep this
        # independent sibling's swing away from the primary route and its
        # *interaction center* within ordinary 1.5m three-dimensional reach
        # at BOTH authored edges, including the airborne OnLeave. x=5.7
        # caused a genuine out_of_trigger denial at 1.62093m on leave.
        authored["steps"].append({"brick":"door","position_meters":[3.6,0,1.35],"params":{"locked":False}})
        recipe.write_text(json.dumps(authored))
        player=test.with_name("fate_native_player"+test.suffix)
        kernel=test.with_name("fate_world_kernel"+test.suffix)
        bundle=root/"bound game"
        if actions_ui:
            invoke(test,project,root,bundle,"--actions")
        else:
            invoke(test,project,"--actions")
            invoke(sys.executable,"-I",source/"native/stage_native_project.py","--root",root,
                   "--project",project,"--runtime",player,"--kernel",kernel,"--output",bundle,"--verify")
        packaged=bundle.rename(root/"relocated bound game")/"bin"/("fate_native_room"+test.suffix)
        assert hashlib.sha256(player.read_bytes()).digest()==hashlib.sha256(packaged.read_bytes()).digest()
        log=invoke(packaged,"--smoke-bundle-headless")
        rows=[line.split(",")[1:] for line in log.splitlines() if line.startswith("NativeTriggerDoorAction,")]
        assert rows==[["zone_ui","OnEnter","side_door","OnUsed"],["zone_ui","OnLeave","side_door","OnUsed"]],rows
        assert "GPU smoke test submitted" in log
        print("Editor-authoring API composed a signed Door interaction; relocated shipping player executed both edges.")
    elif not ui:
        invoke(test,project)
    else:
        bundle=root/"editor export"
        invoke(test,project,root,bundle)
        relocated=bundle.rename(root/"relocated trigger game")
        player=test.with_name("fate_native_player"+test.suffix)
        exported=relocated/"bin"/("fate_native_room"+test.suffix)
        assert hashlib.sha256(player.read_bytes()).digest()==hashlib.sha256(exported.read_bytes()).digest()
        log=invoke(exported,"--smoke-bundle-headless")
        edges=[tuple(row.split(",")[1:3]) for row in log.splitlines() if row.startswith("NativeTriggerZone,")]
        assert edges==[("zone_ui","enter"),("zone_ui","leave")],edges
        assert "GPU smoke test submitted" in log
        print("Editor-created TriggerZone played after exact shipping-player export and relocation.")
