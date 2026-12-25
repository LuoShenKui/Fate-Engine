"""Reject invalid or unsigned cast-shadow settings at the real project entry."""
from hashlib import sha256
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from native_editor_doorless_play_test import stage


def main():
    runtime,source=map(lambda arg:Path(arg).resolve(),sys.argv[1:3])
    with tempfile.TemporaryDirectory(prefix="fate-scene-shadow-profile-") as tmp:
        root=Path(tmp)
        project,recipe=stage(root,source)
        profiles=Path("style/profiles/anime/native-fidelity")
        shutil.copytree(source/profiles,root/profiles)
        preset=root/profiles/"classic-cel.json"
        data=json.loads(project.read_bytes())
        authored=json.loads(preset.read_bytes())
        recipe_before=recipe.read_bytes()
        style={"strength":.66,"softness_texels":1.25,"tint_linear":[.52,.66,.85]}
        cases=[
            ("legacy",None,True,False),
            ("valid",style,True,False),
            ("actor-true",{**style,"actor_cast":True},True,False),
            ("actor-false",{**style,"actor_cast":False},True,False),
            ("actor-number",{**style,"actor_cast":1},False,False),
            ("unknown-field",{**style,"other":True},False,False),
            ("unsigned",style,False,True),
            ("zero",{**style,"strength":0},True,False),
            ("strength",{**style,"strength":1.1},False,False),
            ("softness",{**style,"softness_texels":4},False,False),
            ("tint",{**style,"tint_linear":[-.1,.5,.5]},False,False),
            ("missing",{"strength":.7,"softness_texels":1},False,False),
            ("false-flag",{**style,"strength":False},False,False),
        ]
        for label,spec,valid,stale in cases:
            variant=dict(authored)
            if spec is not None: variant["scene_shadows"]=spec
            preset.write_text(json.dumps(variant))
            ref={"path":f"../../{profiles}/classic-cel.json",
                 "sha256":"0"*64 if stale else sha256(preset.read_bytes()).hexdigest()}
            data["fidelity"]={"default":variant["id"],"presets":[ref]}
            project.write_text(json.dumps(data))
            fresh_project=project.read_bytes()
            fresh_preset=preset.read_bytes()
            result=subprocess.run([runtime,"--check-project",project],cwd=root,
                capture_output=True,text=True,timeout=20)
            assert (result.returncode==0)==valid,(label,result.stdout,result.stderr)
            if not valid and not stale:
                assert "scene shadow" in result.stderr or "scene_shadows" in result.stderr,(label,result.stderr)
            assert project.read_bytes()==fresh_project and preset.read_bytes()==fresh_preset
            assert recipe.read_bytes()==recipe_before
            print(f"{label}: {'accepted' if valid else 'rejected'}")
        # Recipe overrides may customize or explicitly disable signed shadows without
        # modifying the authenticated profile. Reject unknown profile IDs and malformed data.
        signed={**authored,"scene_shadows":{**style,"actor_cast":True}}
        preset.write_text(json.dumps(signed))
        data["fidelity"]={"default":signed["id"],"presets":[{"path":f"../../{profiles}/classic-cel.json",
            "sha256":sha256(preset.read_bytes()).hexdigest()}]}
        project.write_text(json.dumps(data))
        for label,override,valid in [
            ("recipe-valid",{signed["id"]:{**style,"actor_cast":False}},True),
            ("recipe-disable",{signed["id"]:{**style,"strength":0}},True),
            ("recipe-unknown",{"not-a-profile":style},False),
            ("recipe-null",{signed["id"]:None},False),
            ("recipe-range",{signed["id"]:{**style,"softness_texels":-1}},False),
            ("recipe-bool-tint",{signed["id"]:{**style,"tint_linear":[True,.5,.5]}},False),
            ("recipe-array",[],False),
        ]:
            recipe.write_text(json.dumps({**json.loads(recipe_before),"scene_shadow_overrides":override}))
            frozen=recipe.read_bytes(),preset.read_bytes(),project.read_bytes()
            result=subprocess.run([runtime,"--check-project",project],cwd=root,
                capture_output=True,text=True,timeout=20)
            assert (result.returncode==0)==valid,(label,result.stdout,result.stderr)
            assert frozen==(recipe.read_bytes(),preset.read_bytes(),project.read_bytes())
            print(f"{label}: {'accepted' if valid else 'rejected'}")
        recipe.write_bytes(recipe_before)
        actor={"id":"sunny-afternoon","label":"Sunny Afternoon","key":[1,1,1],"key_space":"camera",
               "shadow_tint_linear":[1,1,1]}
        mood={"key":[1,1,-1],"environment_tint_linear":[1.1,1,.9],"sky_tint_linear":[1,1,1.1],
              "shadows":{**style,"actor_cast":True}}
        for label,spec,valid in [
            ("mood-valid",{"sunny-afternoon":mood},True),
            ("mood-unknown",{"unknown":mood},False),
            ("mood-zero-key",{"sunny-afternoon":{**mood,"key":[0,0,0]}},False),
            ("mood-bool-tint",{"sunny-afternoon":{**mood,"sky_tint_linear":[True,1,1]}},False),
            ("mood-invalid-env",{"sunny-afternoon":{**mood,"environment_tint_linear":[2.1,1,1]}},False),
            ("mood-extra",{"sunny-afternoon":{**mood,"extra":1}},False),
            ("mood-invalid-shadow",{"sunny-afternoon":{**mood,"shadows":{**style,"strength":-1}}},False),
            ("mood-array",[mood],False),
        ]:
            variant={**signed,"actor_moods":[actor],"scene_moods":spec}
            preset.write_text(json.dumps(variant))
            data["fidelity"]["presets"][0]["sha256"]=sha256(preset.read_bytes()).hexdigest()
            project.write_text(json.dumps(data))
            frozen=recipe.read_bytes(),preset.read_bytes(),project.read_bytes()
            result=subprocess.run([runtime,"--check-project",project],cwd=root,capture_output=True,text=True,timeout=20)
            assert (result.returncode==0)==valid,(label,result.stdout,result.stderr)
            assert frozen==(recipe.read_bytes(),preset.read_bytes(),project.read_bytes())
            print(f"{label}: {'accepted' if valid else 'rejected'}")
        for label,base_face,mood_face,valid in (
            ("face-key-absent",None,None,True),
            ("face-key-base",{"direction":[.3,.4,-1],"space":"camera"},None,True),
            ("face-key-world",None,{"direction":[-.2,.3,1],"space":"world"},True),
            ("face-key-actor",None,{"direction":[0,.2,1],"space":"actor"},True),
            ("face-key-zero",None,{"direction":[0,0,0],"space":"actor"},False),
            ("face-key-missing-space",None,{"direction":[1,0,0]},False),
            ("face-key-bool",{"direction":[True,0,0],"space":"world"},None,False),
            ("face-key-invalid-space",None,{"direction":[1,0,0],"space":"head"},False),
            ("face-key-extra",None,{"direction":[1,0,0],"space":"camera","extra":1},False),
            ("face-key-tint",None,{"direction":[1,0,0],"space":"camera","tint_linear":[1,.9,.8]},True),
            ("face-key-tint-bool",None,{"direction":[1,0,0],"space":"camera","tint_linear":[True,1,1]},False),
            ("face-key-tint-range",None,{"direction":[1,0,0],"space":"camera","tint_linear":[2.1,1,1]},False),
        ):
            variant={**signed,"actor_moods":[dict(actor)]}
            if base_face is not None: variant["face_key"]=base_face
            if mood_face is not None: variant["actor_moods"][0]["face_key"]=mood_face
            preset.write_text(json.dumps(variant))
            data["fidelity"]["presets"][0]["sha256"]=sha256(preset.read_bytes()).hexdigest()
            project.write_text(json.dumps(data))
            frozen=recipe.read_bytes(),preset.read_bytes(),project.read_bytes()
            result=subprocess.run([runtime,"--check-project",project],cwd=root,
                capture_output=True,text=True,timeout=20)
            assert (result.returncode==0)==valid,(label,result.stdout,result.stderr)
            assert frozen==(recipe.read_bytes(),preset.read_bytes(),project.read_bytes())
            print(f"{label}: {'accepted' if valid else 'rejected'}")
        # Recipe authoring is intentionally disabled for Classic Cel until
        # its Face feature is enabled. Keep that rejection as a control, then
        # use the correctly face-enabled fixture for the positive cases.
        face_variant={**signed,"features":{**signed["features"],"face":True},"actor_moods":[actor],
                      "face_key":{"direction":[0,.3,-1],"space":"camera"}}
        disabled_variant={**face_variant,"features":{**face_variant["features"],"face":False}}
        preset.write_text(json.dumps(disabled_variant))
        data["fidelity"]["presets"][0]["sha256"]=sha256(preset.read_bytes()).hexdigest()
        project.write_text(json.dumps(data))
        recipe.write_bytes(json.dumps({**json.loads(recipe_before),"face_key_overrides":{signed["id"]:{"base":{"direction":[1,0,0],"space":"world"}}}}).encode())
        frozen=recipe.read_bytes(),preset.read_bytes(),project.read_bytes()
        rejected=subprocess.run([runtime,"--check-project",project],cwd=root,capture_output=True,text=True,timeout=20)
        assert rejected.returncode!=0 and frozen==(recipe.read_bytes(),preset.read_bytes(),project.read_bytes())
        print("recipe-face-disabled-feature: rejected")
        preset.write_text(json.dumps(face_variant))
        data["fidelity"]["presets"][0]["sha256"]=sha256(preset.read_bytes()).hexdigest()
        project.write_text(json.dumps(data))
        good={"direction":[.3,.2,-1],"space":"camera","tint_linear":[1,.8,.9]}
        for label,overrides,valid in (
            ("recipe-face-base",{signed["id"]:{"base":good}},True),
            ("recipe-face-mood",{signed["id"]:{"sunny-afternoon":good}},True),
            ("recipe-face-unknown-style",{"missing":{"base":good}},False),
            ("recipe-face-unknown-mood",{signed["id"]:{"missing":good}},False),
            ("recipe-face-invalid-tint",{signed["id"]:{"sunny-afternoon":{**good,"tint_linear":[1,True,1]}}},False),
            ("recipe-face-empty",{signed["id"]:{}},False),
        ):
            recipe.write_bytes(json.dumps({**json.loads(recipe_before),"face_key_overrides":overrides}).encode())
            frozen=recipe.read_bytes(),preset.read_bytes(),project.read_bytes()
            result=subprocess.run([runtime,"--check-project",project],cwd=root,
                capture_output=True,text=True,timeout=20)
            assert (result.returncode==0)==valid,(label,result.stdout,result.stderr)
            assert frozen==(recipe.read_bytes(),preset.read_bytes(),project.read_bytes())
            print(f"{label}: {'accepted' if valid else 'rejected'}")
    print("Scene shadow signed profile contract and old defaults passed.")


if __name__=="__main__":
    main()
