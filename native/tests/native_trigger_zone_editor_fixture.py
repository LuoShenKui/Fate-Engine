"""Stage old Door-only Project, install canonical TriggerZone via actual editor."""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

test, source = (Path(x).resolve() for x in sys.argv[1:3])
ui = len(sys.argv) == 4 and sys.argv[3] == "--ui"
actions = len(sys.argv) == 4 and sys.argv[3] == "--actions"
actions_ui = len(sys.argv) == 4 and sys.argv[3] == "--actions-ui"
audio = len(sys.argv) == 4 and sys.argv[3] == "--audio"
audio_ui = len(sys.argv) == 4 and sys.argv[3] == "--audio-ui"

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
    if audio or audio_ui:
        frames=2048
        pcm=b"".join(struct.pack("<h",(frames-i)*(4 if i%11<5 else -4)) for i in range(frames))
        wav=fixtures/"door-click.wav"
        wav.write_bytes(b"RIFF"+struct.pack("<I",36+len(pcm))+b"WAVEfmt "+
                       struct.pack("<IHHIIHH",16,1,1,48000,96000,2,16)+b"data"+struct.pack("<I",len(pcm))+pcm)
        manifest=fixtures/"door-click.asset.json"
        manifest.write_text(json.dumps({"asset":{"id":"fate.fixture.original-door-click","name":"Original short click","version":"0.1.0","type":"AudioAsset"},
          "runtime":{"format":"wav","entry":wav.name,"sha256":hashlib.sha256(wav.read_bytes()).hexdigest()},
          "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
          "license":{"id":"Fate-Internal-Original","redistribution":True},"dependencies":[]}))
        if audio:
            invoke(test,project,"--audio")
        else:
            recipe=fixtures/"navigation.recipe.json"
            authored=json.loads(recipe.read_text())
            authored["steps"][0]["instance_id"]="primary_door"
            recipe.write_text(json.dumps(authored))
            bundle=root/"editor audio export"
            invoke(test,project,root,bundle,"--audio")
            saved=json.loads(recipe.read_text())
            expected=authored
            expected["steps"][0]["slot_bindings"]={"audio.open_close":{"version":1,"asset_manifest":manifest.name,"sha256":hashlib.sha256(manifest.read_bytes()).hexdigest()}}
            assert saved==expected,"only audio slot may change"
            indexed={row["path"]:row["sha256"] for row in json.loads((bundle/"bundle.json").read_text())["files"]}
            for asset in (manifest,wav):
                assert indexed["project/native/fixtures/"+asset.name]==hashlib.sha256(asset.read_bytes()).hexdigest()
            # Relocate, remove disposable source and execute actual shipping player.
            isolated=bundle.rename(root/"relocated audio game")
            exe=isolated/"bin"/("fate_native_room"+test.suffix)
            player=test.with_name("fate_native_player"+test.suffix)
            assert hashlib.sha256(player.read_bytes()).digest()==hashlib.sha256(exe.read_bytes()).digest()
            shutil.rmtree(fixtures)
            log=invoke(exe,"--smoke-bundle-headless")
            assert "Reviewed Door audio OnUsed,primary_door,open" in log
            assert "Reviewed Door audio OnUsed,primary_door,close" in log
            assert "Door OnUsed open/close produced finite spatial PCM" in log
            print("Actual editor-authored AudioAsset exact shipping bundle, source-hidden relocation and authoritative cue events.")
    elif actions or actions_ui:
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
