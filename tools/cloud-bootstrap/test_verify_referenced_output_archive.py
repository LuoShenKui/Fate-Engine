import hashlib
import json
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import zstandard
from verify_referenced_output_archive import verify_reference_archive
from verify_segmented_archive import sha


class RestoreTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = Path(self.tmp.name)
        self.data = self.base / "data"; self.data.mkdir()
        self.output = self.base / "out"; self.output.mkdir()
        self.rep = self.data / "representation.json"
        self.receipt = self.data / "receipt.json"
        self.dest = self.output / "restored"
        self.sources = {}
        self.members = {}
        self.archives = {}
        self.make("first", "a", b"first")
        self.make("second", "b", b"second")
        self.receipt.write_text(json.dumps({"commit":"x","tree":"y","artifact_sha256":{n:e["sha256"] for n,e in self.members.items()}}))
        self.save()

    def tearDown(self):
        self.tmp.cleanup()

    def make(self, key, name, expected, actual=None):
        if actual is None: actual = expected
        d = self.data / key; d.mkdir(exist_ok=True)
        payload = d / name; payload.write_bytes(actual); payload.chmod(0o755)
        e = {"sha256":hashlib.sha256(expected).hexdigest(),"size_bytes":len(expected),"mode":0o755}
        m = d / "manifest.json"; m.write_text(json.dumps({"members":{name:e}}))
        a = d / f"{key}.tar.zst"
        with a.open("wb") as f, zstandard.ZstdCompressor().stream_writer(f) as z, tarfile.open(fileobj=z,mode="w|") as t:
            t.add(m,arcname="ARCHIVE-MANIFEST.json");t.add(payload,arcname=name)
        self.sources[key]=(a,m);self.members[name]={**e,"archive":key}
        self.archives[key]={"file":a.name,"sha256":sha(a),"size_bytes":a.stat().st_size,"manifest_sha256":sha(m)}

    def save(self, version=1):
        self.rep.write_text(json.dumps({"version":version,"commit":"x","tree":"y","source_receipt_sha256":sha(self.receipt),"members":self.members,"archives":self.archives}))

    def run_restore(self, names=("a","b"), dest=None, fixed=None):
        return verify_reference_archive(self.rep, fixed or sha(self.rep), self.receipt, self.sources, self.dest if dest is None else dest, names)

    def assert_no_partial(self):
        self.assertFalse(self.dest.exists())
        self.assertEqual(list(self.output.glob(".restored.fate-stage-*")), [])

    def test_positive(self):
        self.assertEqual(self.run_restore()["restored_members"],2)
        self.assertEqual((self.dest/"a").read_bytes(),b"first")
        self.assertEqual((self.dest/"b").read_bytes(),b"second")
        self.assertEqual(list(self.output.glob(".restored.fate-stage-*")),[])

    def test_wrong_second_source_archive_digest(self):
        self.archives["second"]["sha256"]="0"*64;self.save()
        with self.assertRaises(ValueError):self.run_restore()
        self.assert_no_partial()

    def test_second_source_stream_digest_failure(self):
        self.make("second","b",b"second",b"broken");self.save()
        with self.assertRaises(ValueError):self.run_restore()
        self.assert_no_partial()

    def test_existing_refusal(self):
        self.dest.mkdir();(self.dest/"sentinel").write_text("preserve")
        with self.assertRaises(ValueError):self.run_restore()
        self.assertEqual((self.dest/"sentinel").read_text(),"preserve")

    def test_bad_version_bool(self):
        self.save(True)
        with self.assertRaises(ValueError):self.run_restore()
        self.assert_no_partial()

    def test_fixed_representation_digest(self):
        with self.assertRaises(ValueError):self.run_restore(fixed="0"*64)
        self.assert_no_partial()

    def test_traversal_refusal(self):
        with self.assertRaises(ValueError):self.run_restore(names=("../outside",))
        self.assert_no_partial()

    def test_source_destination_refusal(self):
        target=self.data/"forbidden"
        with self.assertRaises(ValueError):self.run_restore(dest=target)
        self.assertFalse(target.exists())

    def test_race_destination_not_overwritten(self):
        from verify_referenced_output_archive import publish_noreplace
        def race(stage, destination):
            destination.mkdir();(destination/"sentinel").write_text("preserve")
            publish_noreplace(stage,destination)
        with patch("verify_referenced_output_archive.publish_noreplace",side_effect=race):
            with self.assertRaises(OSError):self.run_restore()
        self.assertEqual((self.dest/"sentinel").read_text(),"preserve")
        self.assertEqual(list(self.output.glob(".restored.fate-stage-*")),[])


if __name__ == "__main__":
    unittest.main()
