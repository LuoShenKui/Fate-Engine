"""Author a signed peer via the production transaction API, not manual descriptor edits."""
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from native_character_revision_test import glb_variant
from native_editor_doorless_play_test import stage


def exercise(driver, project, recipe, root, source, primary_payload):
    # The peer uses an independently signed GLB and profile, never mutates the
    # primary source, and is not an externally downloaded character.
    from native_editor_bind_character_test import add_character
    def edit(data):
        data["asset"]["generator"] = "Independent signed peer authoring fixture"
        data["materials"] = [{"name": "PeerSkin"}]
        for primitive in data["meshes"][0]["primitives"]:
            primitive["material"] = 0
    payload = glb_variant(primary_payload, edit)
    peer_manifest = add_character(project, "peer", payload, "peer.glb")
    changed = add_character(project, "peer-tampered", payload + b"corrupt", "peer-tampered.glb",
                            hashlib.sha256(payload).hexdigest())
    no_normals = add_character(project, "peer-no-normals", (project.parent/"skinned_triangle.glb").read_bytes(), "peer-no-normals.glb")
    folder = project.parent / "characters"
    material = folder / "peer.material.json"
    material.write_text(json.dumps({"version": 1, "materials": {
        "PeerSkin": {"semantic": "Skin", "base_color_rgb": [0.4, 0.5, 0.6]}
    }}))
    identity = folder / "peer.identity.json"
    identity.write_text(json.dumps({"version": 1, "asset_sha256": hashlib.sha256(payload).hexdigest(),
                                    "shapes": []}))
    wrong_identity = folder / "wrong.identity.json"
    wrong_identity.write_text(json.dumps({"version": 1, "asset_sha256": "0"*64, "shapes": []}))
    def signed(path):
        return [path.relative_to(project.parent).as_posix(),
                hashlib.sha256(path.read_bytes()).hexdigest()]
    profiles = [*signed(material), *signed(identity)]
    escaped = root / "external-peer-material.json"
    escaped.write_bytes(material.read_bytes())
    # A project-local link cannot traverse a symlink to otherwise valid data.
    escaping = folder / "escaping.material.json"
    escaping.write_text(json.dumps({"version":1,"materials":{"PeerSkin":{"semantic":"Skin",
        "face_field":{"png":"../../../external-peer-material.json",
                       "sha256":hashlib.sha256(escaped.read_bytes()).hexdigest()}}}}))
    nonportable = folder / "nonportable.asset.json"
    invalid_manifest = json.loads((project.parent/peer_manifest).read_bytes())
    invalid_manifest["runtime"]["entry"] = "peer:asset.glb"
    nonportable.write_text(json.dumps(invalid_manifest))
    symlink = folder / "peer-symlink.json"
    try:
        symlink.symlink_to(escaped)
    except OSError:
        symlink = None
    before = project.read_bytes()
    recipe_bytes = recipe.read_bytes()
    immutable = {p: p.read_bytes() for p in folder.iterdir() if p.is_file() and not p.is_symlink()}
    def run(mode, manifest=peer_manifest, links=profiles):
        command = [str(driver), str(project), str(manifest), "peer-" + mode, *links]
        p = subprocess.run(command, capture_output=True, text=True, timeout=35)
        print(p.stdout+p.stderr, end="")
        assert p.returncode == 0, (command,p.returncode,p.stdout,p.stderr)
        return p.stdout

    for mode, chosen, links, expected in (
        ("dirty", peer_manifest, profiles, "saved Project"),
        ("invalid-id", peer_manifest, profiles, "Invalid additional actor identity"),
        ("nonfinite", peer_manifest, profiles, "finite position/yaw"),
        ("bad-yaw", peer_manifest, profiles, "finite position/yaw"),
        ("wrong-type", "navigation.asset.json", [], "Choose a cooked CharacterAsset"),
        ("absolute", project.parent / peer_manifest, [], "portable relative"),
        ("tampered", changed, [], "checksum mismatch"),
        ("nonportable", nonportable.relative_to(project.parent).as_posix(), [], "portable relative"),
        ("escape-image", peer_manifest, [*signed(escaping), *profiles[2:]], "Project-local regular file"),
        ("no-normals", no_normals, [], "must supply nonzero vertex normals"),
        ("profile-digest", peer_manifest, [profiles[0], "0"*64, *profiles[2:]], "profile checksum mismatch"),
        ("wrong-identity", peer_manifest, [*profiles[:2], *signed(wrong_identity)], "Identity profile must bind"),
        ("refuse", peer_manifest, profiles, "simulated peer preflight refusal"),
        ("stale-project", peer_manifest, profiles, "changed on disk"),
        ("stale-recipe", peer_manifest, profiles, "changed on disk"),
    ):
        assert expected in run(mode, chosen, links), mode
        assert project.read_bytes() == before + (b"\n" if mode=="stale-project" else b"")
        assert recipe.read_bytes() == recipe_bytes + (b"\n" if mode=="stale-recipe" else b"")
        if mode=="stale-project":project.write_bytes(before)
        if mode=="stale-recipe":recipe.write_bytes(recipe_bytes)

    # Simulate a cooperating renderer preflight writing one selected dependency
    # after the descriptor loader has already verified it. No binding may publish.
    for mode, path in (("drift-profile",material), ("drift-manifest",project.parent/peer_manifest),
                       ("drift-payload",folder/"peer.glb")):
        assert "dependency changed during preflight" in run(mode)
        assert project.read_bytes()==before and recipe.read_bytes()==recipe_bytes
        assert path.read_bytes()==immutable[path]+b"\n"
        path.write_bytes(immutable[path])

    if symlink is not None:
        assert "without symlinks" in run("symlink", peer_manifest, [*signed(symlink), *profiles[2:]])
        assert project.read_bytes()==before and recipe.read_bytes()==recipe_bytes

    spec = importlib.util.spec_from_file_location("fate_stage_native_project", source/"native/stage_native_project.py")
    stage_module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(stage_module)
    run("success")
    after = json.loads(project.read_bytes())
    entry = after.pop("additional_actors")
    assert after == json.loads(before)
    assert entry == [{"id":"peer_1","yaw_degrees":45.0,"character":{
        "asset_manifest":peer_manifest, "position_meters":[3.25,1.0,0.25], "binding":"scene",
        "material_profile":{"path":profiles[0],"sha256":profiles[1]},
        "identity_profile":{"path":profiles[2],"sha256":profiles[3]},
    }}]
    closure = stage_module.Closure(root)
    closure.collect(project)
    for path in (project.parent/peer_manifest, folder/"peer.glb", material, identity):
        assert closure.inputs[path.relative_to(root)] == hashlib.sha256(path.read_bytes()).hexdigest()
    bound = project.read_bytes()
    for mode, message in (("existing","only one additional"), ("existing-other","only one additional"),
                          ("remove-missing","No additional actor"),
                          ("remove-refuse","simulated peer preflight refusal")):
        assert message in run(mode)
        assert project.read_bytes()==bound
    run("remove-success")
    assert project.read_bytes() == before
    assert recipe.read_bytes()==recipe_bytes
    assert all(path.read_bytes()==contents for path,contents in immutable.items())
    restored = stage_module.Closure(root)
    restored.collect(project)
    assert (folder/"peer.glb").relative_to(root) not in restored.inputs
    print("Peer signed GLB/profile closure and primary preservation verified; removal retains author assets.")


def main():
    driver,source = (Path(arg).resolve() for arg in sys.argv[1:3])
    from native_editor_bind_character_test import add_character, renderable_rig
    with tempfile.TemporaryDirectory(prefix="fate-peer-authoring-") as tmp:
        root=Path(tmp)
        project,recipe=stage(root,source)
        rig=renderable_rig((project.parent/"skinned_triangle.glb").read_bytes())
        valid=add_character(project,"rigged",rig)
        subprocess.run([str(driver),str(project),valid,"success"],check=True,timeout=30)
        exercise(driver,project,recipe,root,source,rig)


if __name__=="__main__":
    main()
