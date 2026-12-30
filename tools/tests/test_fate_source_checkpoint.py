import json
from pathlib import Path
import subprocess
import tempfile
import unittest
import zipfile


TOOL = Path(__file__).resolve().parents[1] / "fate_source_checkpoint.py"


class SourceCheckpointTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.source = self.root / "source"
        self.dest = self.root / "fresh"
        self.source.mkdir()
        self.git(self.source, "init", "-q")
        self.git(self.source, "config", "user.email", "checkpoint@example.invalid")
        self.git(self.source, "config", "user.name", "Checkpoint Test")
        (self.source / "main.txt").write_text("old\n")
        (self.source / "delete.txt").write_text("remove me\n")
        self.git(self.source, "add", ".")
        self.git(self.source, "commit", "-qm", "baseline")
        self.base = self.git(self.source, "rev-parse", "HEAD")
        self.git(self.root, "clone", "-q", "--no-local", str(self.source), str(self.dest))
        self.git(self.dest, "config", "user.email", "checkpoint@example.invalid")
        self.git(self.dest, "config", "user.name", "Checkpoint Test")
        (self.source / "main.txt").write_text("new\n")
        (self.source / "art.blend").write_bytes(bytes(range(256)) * 300 + b"\0BLENDER")
        (self.source / "delete.txt").unlink()
        executable = self.source / "entry.sh"
        executable.write_text("#!/bin/sh\nexit 0\n")
        executable.chmod(0o755)
        self.git(self.source, "add", "-A")
        self.git(self.source, "commit", "-qm", "candidate")
        self.candidate = self.git(self.source, "rev-parse", "HEAD")
        self.tree = self.git(self.source, "rev-parse", "HEAD^{tree}")
        self.archive = self.root / "checkpoint.zip"

    def git(self, repo, *args):
        return subprocess.check_output(
            ["git", "-C", str(repo), *args], stderr=subprocess.PIPE, text=True
        ).strip()

    def tool(self, repo, *args, success=True):
        result = subprocess.run(
            ["python3", str(TOOL), "--repo", str(repo), *map(str, args)],
            check=False, text=True, capture_output=True
        )
        self.assertEqual(result.returncode, 0 if success else 1, result.stderr)
        return result

    def create(self):
        return json.loads(self.tool(self.source, "create", "--base", self.base,
                                    self.archive).stdout)

    def test_fresh_restore_exact_text_binary_mode_and_deletion(self):
        receipt = self.create()
        absent = subprocess.run(["git", "-C", str(self.dest), "cat-file", "-e",
                                 self.candidate], capture_output=True)
        self.assertNotEqual(absent.returncode, 0)
        self.tool(self.dest, "verify", self.archive)
        self.assertEqual(self.git(self.dest, "status", "--porcelain"), "")
        self.tool(self.dest, "restore", self.archive)
        self.assertEqual(self.tree, self.git(self.dest, "write-tree"))
        self.assertEqual(receipt["candidate_tree"], self.tree)
        self.assertEqual((self.dest / "art.blend").read_bytes(),
                         (self.source / "art.blend").read_bytes())
        self.assertEqual((self.dest / "main.txt").read_text(), "new\n")
        self.assertFalse((self.dest / "delete.txt").exists())
        self.assertTrue((self.dest / "entry.sh").stat().st_mode & 0o100)
        self.assertEqual(receipt["acceptance"]["visual"], "not_evaluated")

    def rewrite_zip(self, name, patch_transform=lambda x: x,
                    receipt_transform=lambda x: x):
        with zipfile.ZipFile(self.archive) as source:
            patch = patch_transform(source.read("candidate.patch"))
            receipt = receipt_transform(json.loads(source.read("receipt.json")))
        changed = self.root / name
        with zipfile.ZipFile(changed, "w") as z:
            z.writestr("candidate.patch", patch)
            z.writestr("receipt.json", json.dumps(receipt))
        return changed

    def test_corrupt_binary_patch_rejected_without_worktree_mutation(self):
        self.create()
        changed = self.rewrite_zip("corrupt.zip", lambda p: p + b"tamper")
        result = self.tool(self.dest, "restore", changed, success=False)
        self.assertIn("SHA-256/length mismatch", result.stderr)
        self.assertEqual(self.git(self.dest, "status", "--porcelain"), "")

    def test_forged_candidate_tree_rejected_without_worktree_mutation(self):
        self.create()
        changed = self.rewrite_zip("forged.zip", receipt_transform=lambda r: {
            **r, "candidate_tree": self.git(self.dest, "rev-parse", "HEAD^{tree}")
        })
        result = self.tool(self.dest, "restore", changed, success=False)
        self.assertIn("Candidate tree mismatch", result.stderr)
        self.assertEqual(self.git(self.dest, "status", "--porcelain"), "")

    def test_create_rejects_uncommitted_asset(self):
        (self.source / "forgotten.blend").write_bytes(b"not committed")
        result = self.tool(self.source, "create", "--base", self.base,
                           self.archive, success=False)
        self.assertIn("Repository is dirty", result.stderr)
        self.assertFalse(self.archive.exists())

    def test_restore_rejects_dirty_checkout_and_wrong_base(self):
        self.create()
        user_file = self.dest / "user-work.txt"
        user_file.write_text("do not overwrite")
        result = self.tool(self.dest, "restore", self.archive, success=False)
        self.assertIn("Repository is dirty", result.stderr)
        self.assertEqual(user_file.read_text(), "do not overwrite")
        self.git(self.dest, "add", ".")
        self.git(self.dest, "commit", "-qm", "unrelated")
        result = self.tool(self.dest, "restore", self.archive, success=False)
        self.assertIn("exact pinned base", result.stderr)
        self.assertEqual(self.git(self.dest, "status", "--porcelain"), "")

    def test_existing_archive_not_replaced(self):
        self.create()
        prior = self.archive.read_bytes()
        self.tool(self.source, "create", "--base", self.base,
                  self.archive, success=False)
        self.assertEqual(self.archive.read_bytes(), prior)


if __name__ == "__main__":
    unittest.main()
