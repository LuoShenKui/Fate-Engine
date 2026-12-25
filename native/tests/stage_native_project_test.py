#!/usr/bin/env python3
"""Offline staging regression; no system executable or outside asset is invoked."""
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest

TOOL = Path(__file__).resolve().parents[1]/"stage_native_project.py"
spec = importlib.util.spec_from_file_location("native_stage", TOOL)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class ClosureTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.parent = Path(self.temp.name).resolve()
        self.root = self.parent/"root"
        self.root.mkdir()
        self.bin = self.parent/"fake"
        self.bin.write_bytes(b"not executed")
        (self.root/"unrelated.txt").write_text("omit")
        mesh = self.root/"asset.glb"
        mesh.write_bytes(b"fixture asset")
        self.store("asset.json", {"license": {"id": "CC0-1.0", "redistribution": True}, "dependencies": [],"runtime": {
            "format": "glb","entry": "asset.glb","sha256": module.digest(mesh)}})
        self.store("recipe.json", {"steps": []})
        self.store("lock.json", {"packages": []})
        self.project = self.root/"room.json"
        self.base = {"asset_manifest": "asset.json","recipe": "recipe.json","brick_lockfile": "lock.json"}
        self.store("room.json",self.base)

    def store(self,name,body):
        (self.root/name).write_text(json.dumps(body))

    def invoke(self,out="bundle"):
        return module.stage(self.root,self.project,self.bin,self.bin,self.parent/out,verify=False)

    def test_exact_closure_without_unrelated_files(self):
        info=self.invoke()
        names={x["path"] for x in info["files"]}
        suffix = ".exe" if os.name == "nt" else ""
        self.assertEqual(names, {f"bin/fate_native_room{suffix}", f"bin/fate_world_kernel{suffix}", "project/room.json",
            "project/asset.json","project/asset.glb","project/recipe.json","project/lock.json"})
        self.assertFalse((self.parent/"bundle"/"project"/"unrelated.txt").exists())
        for record in info["files"]:
            self.assertEqual(record["sha256"],module.digest(self.parent/"bundle"/record["path"]))

    def test_sprint_motion_is_a_verified_bundle_dependency(self):
        clip=self.root/"sprint-motion.json"
        clip.write_text('{"version":1,"tracks":[]}')
        motion={"path":clip.name,"sha256":module.digest(clip)}
        self.store("room.json",dict(self.base,character={
            "asset_manifest":"asset.json","sprint":{"motion":motion}}))
        info=self.invoke()
        self.assertIn("project/sprint-motion.json",{x["path"] for x in info["files"]})
        clip.write_text("{}")
        with self.assertRaisesRegex(ValueError,"checksum mismatch"):
            self.invoke("modified")
        clip.unlink()
        with self.assertRaises(FileNotFoundError):
            self.invoke("missing")

    def test_routed_signed_surface_material_is_not_a_path_dependency(self):
        clip=self.root/"motion.json"
        clip.write_text('{"version":1,"tracks":[]}')
        signed={"path":clip.name,"sha256":module.digest(clip)}
        actor={"id":"peer","support_sole_material":"Shoe_Material","character":{
            "asset_manifest":"asset.json","binding":"scene","route_goal_meters":[1,0,0],
            "locomotion":{"walk_cycle_meters":1.4,"walk_support":{},
                          **{role:signed for role in ("idle","move","air")}}}}
        doc=dict(self.base,character={"asset_manifest":"asset.json"},additional_actors=[actor])
        self.store("room.json",doc)
        info=self.invoke()
        files={r["path"] for r in info["files"]}
        self.assertIn("project/motion.json",files)
        self.assertNotIn("project/Shoe_Material",files)
        self.assertEqual(json.loads((self.parent/"bundle/project/room.json").read_text()),doc)
        actor["support_sole_material"]=7
        self.store("room.json",doc)
        with self.assertRaisesRegex(ValueError,"Invalid routed support sole material"):
            self.invoke("bad")
        actor["support_sole_material"]="Shoe_Material"
        actor["character"]["locomotion"].pop("walk_support")
        self.store("room.json",doc)
        with self.assertRaisesRegex(ValueError,"requires authored routed walk support"):
            self.invoke("orphan")
        actor["character"]["locomotion"]["walk_support"]={}
        del actor["support_sole_material"]
        self.store("room.json",doc)
        with self.assertRaisesRegex(ValueError,"requires signed sole material"):
            self.invoke("missing_selector")

    def test_never_replaces_an_existing_destination(self):
        (self.parent/"bundle").mkdir()
        with self.assertRaisesRegex(ValueError,"new destination"):
            self.invoke()

    def test_rejects_escaped_dependencies(self):
        (self.parent/"outside.json").write_text("{}")
        self.store("room.json",dict(self.base,recipe="../outside.json"))
        with self.assertRaisesRegex(ValueError,"outside the staging root"):
            self.invoke()

    def test_rejects_symlink_even_within_root(self):
        (self.root/"linked.json").symlink_to(self.root/"recipe.json")
        self.store("room.json",dict(self.base,recipe="linked.json"))
        with self.assertRaisesRegex(ValueError,"non-symlink"):
            self.invoke()

    def test_rejects_corrupt_asset(self):
        (self.root/"asset.glb").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError,"checksum mismatch"):
            self.invoke()
        self.assertFalse((self.parent/"bundle").exists())


if __name__ == "__main__":
    unittest.main()
