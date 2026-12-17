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
