"""Drive actual native menu/modal/inspector through the existing SDL/ImGui test."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from native_editor_doorless_play_test import stage
from native_editor_bind_character_test import add_character, renderable_rig
from native_character_revision_test import glb_variant


def main():
    workspace, binder, source = [Path(x).resolve() for x in sys.argv[1:4]]
    with tempfile.TemporaryDirectory(prefix="fate-peer-ui-") as tmp:
        root=Path(tmp)
        project, recipe=stage(root,source)
        primary=renderable_rig((project.parent/"skinned_triangle.glb").read_bytes())
        primary_manifest=add_character(project,"ui-primary",primary,"ui-primary.glb")
        peer=glb_variant(primary,lambda model:model["asset"].update(generator="Independent UI peer fixture"))
        peer_manifest=add_character(project,"ui-peer",peer,"ui-peer.glb")
        subprocess.run([str(binder),str(project),primary_manifest,"success"],check=True,timeout=30)
        before=project.read_bytes()
        recipe_bytes=recipe.read_bytes()
        source_bytes={p:p.read_bytes() for p in (project.parent/"characters").iterdir() if p.is_file()}
        result=subprocess.run([str(workspace),str(project),"--scene-character-authoring-ui",peer_manifest],
                              capture_output=True,text=True,timeout=150)
        print(result.stdout+result.stderr,end="")
        assert result.returncode==0, result.returncode
        assert project.read_bytes()==before and recipe.read_bytes()==recipe_bytes
        assert all(p.read_bytes()==contents for p,contents in source_bytes.items())
        assert "additional_actors" not in json.loads(project.read_bytes())


if __name__=="__main__":
    main()
