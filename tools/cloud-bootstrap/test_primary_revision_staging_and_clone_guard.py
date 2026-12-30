"""Actual CPU path and exact clone-inventory guard tests; no native GPU."""
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import tempfile

from primary_revision_clone_guard import verify_primary_revision_clone

ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location("stage",ROOT/"native/tests/stage_primary_character_revision_test.py")
stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)


def need(ok,why):
    if not ok:raise RuntimeError(why)


def put(path,obj):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(json.dumps(obj) if isinstance(obj,dict) else obj)


def hashes(root):
    return {str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in root.rglob("*") if p.is_file()}


def paths(root):
    base=root/"base";other=root/"other";base.mkdir();other.mkdir()
    for folder in (base,other):
        put(folder/"character.glb",folder.name)
        put(folder/"character.asset.json",{"runtime":{"entry":"character.glb","sha256":stage.sha(folder/"character.glb")}})
        put(folder/"material.json",{})
        put(folder/"recipe.json",{})
        put(folder/"cooked.project.json",{"character":{"asset_manifest":"character.asset.json",
              "material_profile":{"path":"material.json","sha256":stage.sha(folder/"material.json")}},"recipe":"recipe.json"})
    out=root/"must-not-create"
    sentinel=root/"outside";sentinel.write_text("untouched")
    def reject(path,change,expected,output=out):
        raw=path.read_bytes();doc=json.loads(raw);change(doc);put(path,doc)
        try:
            stage.main(base/"cooked.project.json",other/"cooked.project.json",output)
        except ValueError as e:
            need(expected in str(e),"unexpected path rejection: "+str(e))
        else:raise RuntimeError("unsafe staging path accepted")
        finally:path.write_bytes(raw)
        need(not output.exists() and sentinel.read_text()=="untouched","unsafe staging mutated output or outside sentinel")
    reject(other/"cooked.project.json",lambda d:d["character"].update(asset_manifest="../outside"),"escaped")
    reject(other/"cooked.project.json",lambda d:d["character"].update(asset_manifest=str(sentinel)),"escaped")
    for value in ("../outside",str(sentinel),"C:\\outside","sub/../../outside"):
        reject(other/"character.asset.json",lambda d,v=value:d["runtime"].update(entry=v),"exact CharacterAsset payload")
    reject(base/"cooked.project.json",lambda d:d.update(recipe="../outside"),"escaped")
    reject(base/"cooked.project.json",lambda d:d["character"]["material_profile"].update(path="../outside"),"escaped")
    reject(base/"cooked.project.json",lambda d:None,"outside both",other/"nested")
    (other/"symlink").symlink_to(sentinel)
    reject(base/"cooked.project.json",lambda d:None,"symlink")
    need((other/"symlink").is_symlink(),"stage unexpectedly changed source symlink")
    (other/"symlink").unlink()
    (base/"peer-current").mkdir()
    reject(base/"cooked.project.json",lambda d:None,"Reserved staging")
    need((base/"peer-current").is_dir(),"reserved source path changed")


def clone(root):
    root.mkdir()
    main="cooked.project.json"
    original={"character":{"asset_manifest":"original/character.asset.json"},"recipe":"scene.recipe.json"}
    brick={"character":{"asset_manifest":"original/character.asset.json"},"recipe":"brick-revision.recipe.json"}
    put(root/main,original);put(root/"brick-revision.project.json",brick)
    for name in ("peer-current/character.asset.json","peer-current/character.glb","brick-door/manifest.json","brick-revision.lock.json",
                 "peer-alternate/character.asset.json","peer-alternate/character.glb","brick-alternate.manifest.json","brick-alternate.lock.json",
                 "scene.recipe.json"):
        put(root/name,name)
    before=hashes(root)
    expected=copy.deepcopy(original);x=struct.unpack("<f",struct.pack("<f",2.65))[0]
    expected["additional_actors"]=[{"id":"qa_peer","yaw_degrees":0.,"character":{"asset_manifest":"peer-current/character.asset.json",
                                    "position_meters":[x,0.,1.5],"binding":"scene"}}]
    put(root/main,expected)
    final=copy.deepcopy(brick);final["character"]["asset_manifest"]="reviewed-character-revision/character.asset.json"
    put(root/"brick-revision.project.json",final)
    for dst,src in (("peer-current/character.asset.json","peer-alternate/character.asset.json"),("peer-current/character.glb","peer-alternate/character.glb"),
                    ("brick-door/manifest.json","brick-alternate.manifest.json"),("brick-revision.lock.json","brick-alternate.lock.json")):
        (root/dst).write_bytes((root/src).read_bytes())
    after=hashes(root);r=verify_primary_revision_clone(root,main,before,after,original,brick)
    need(len(r["exact_expected_changed_files"])==6,"expected six exact changed files")
    def reject(alter,why):
        snapshot={p:p.read_bytes() for p in root.rglob("*") if p.is_file()}
        alter()
        try:verify_primary_revision_clone(root,main,before,hashes(root),original,brick)
        except ValueError as e:need(why in str(e),"unexpected clone refusal: "+str(e))
        else:raise RuntimeError("invalid clone mutation accepted")
        finally:
            for p in root.rglob("*"):
                if p.is_file() and p not in snapshot:p.unlink()
            for p,data in snapshot.items():p.write_bytes(data)
    reject(lambda:put(root/"extra.txt","unexpected"),"added/removed")
    reject(lambda:(root/"scene.recipe.json").unlink(),"added/removed")
    reject(lambda:put(root/"scene.recipe.json","modified"),"changed-file mismatch")
    reject(lambda:put(root/"peer-current/character.glb","peer-current/character.glb"),"changed-file mismatch")
    reject(lambda:put(root/"peer-current/character.glb","wrong new"),"exact external alternate")
    reject(lambda:put(root/main,dict(expected,unexpected=True)),"final Project differs")
    reject(lambda:put(root/"brick-revision.project.json",dict(final,unexpected=True)),"final Brick Project changed")


if __name__=="__main__":
    with tempfile.TemporaryDirectory(prefix="fate-primary-guard-") as temp:
        root=Path(temp);paths(root);clone(root/"clone")
    print("CPU staging path guard: unsafe manifest/payload/recipe/material, source-internal output, symlink/reserved path rejected before output; exact six-file clone end-state positive and seven mutation negatives PASS. Synthetic helper proof, not native UI/transaction admission.")
