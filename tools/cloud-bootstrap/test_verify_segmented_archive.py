#!/usr/bin/env python3
import hashlib
import io
import json
from pathlib import Path
import stat
import tarfile
import tempfile
import unittest
import zstandard
from verify_segmented_archive import verify_archive, restore, sha


class SegmentedArchiveTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = Path(self.tmp.name).resolve()
        self.root = self.base / "original"
        self.root.mkdir()
        self.repdir = self.base / "representation"
        self.repdir.mkdir()
        self.files = {"direct.txt": (b"direct source\n", 0o644), "nested/binary": (b"binary\x00\xFF\n", 0o755)}
        for name, (payload, mode) in self.files.items():
            p = self.root / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(payload); p.chmod(mode)
        self.manifest = self.root / "SOURCE-AND-ARCHIVE-SHA256SUMS"
        self.manifest.write_text("".join(hashlib.sha256(payload).hexdigest()+"  "+name+"\n" for name,(payload,_) in self.files.items()))
        self.rep = self.repdir / "representation.json"
        self.segment = self.repdir / "test.tar.zst"

    def tearDown(self):
        self.tmp.cleanup()

    def make_segment(self, rows):
        with self.segment.open("wb") as raw, zstandard.ZstdCompressor(level=1).stream_writer(raw, closefd=False) as z, tarfile.open(fileobj=z, mode="w|") as t:
            for name,payload,mode in rows:
                info=tarfile.TarInfo(name);info.size=len(payload);info.mode=mode
                t.addfile(info,io.BytesIO(payload))
        data={"version":1,"original_manifest_sha256":sha(self.manifest),"members":{},"segments":{"test":{"file":self.segment.name,"sha256":sha(self.segment),"size_bytes":self.segment.stat().st_size}}}
        for name,(payload,mode) in self.files.items():
            data["members"][name]={"sha256":hashlib.sha256(payload).hexdigest(),"size_bytes":len(payload),"mode":mode,"storage":"test" if name=="nested/binary" else "direct"}
        self.rep.write_text(json.dumps(data))
        return data

    def valid(self):
        return self.make_segment([("nested/binary",*self.files["nested/binary"])])

    def test_direct_and_hybrid_restore_exact(self):
        self.assertEqual(len(verify_archive(self.root)[0]),2)
        self.valid()
        self.assertEqual(len(verify_archive(self.root,self.rep)[1]),1) # both copies coexist before retirement
        (self.root/"nested/binary").unlink()
        records,_=verify_archive(self.root,self.rep)
        self.assertEqual(len(records),2)
        dest=restore(self.root,self.rep,self.base/"fresh",list(self.files))
        for n,(payload,mode) in self.files.items():
            self.assertEqual((dest/n).read_bytes(),payload)
            self.assertEqual(stat.S_IMODE((dest/n).stat().st_mode),mode)
        self.assertFalse((self.root/"nested/binary").exists())

    def test_missing_member(self):
        self.make_segment([])
        with self.assertRaisesRegex(ValueError,"missing compressed member"):
            verify_archive(self.root,self.rep)

    def test_extra_member(self):
        self.make_segment([("nested/binary",*self.files["nested/binary"]),("extra",b"x",0o644)])
        with self.assertRaisesRegex(ValueError,"unexpected compressed member"):
            verify_archive(self.root,self.rep)

    def test_wrong_segment_digest(self):
        data=self.valid();data["segments"]["test"]["sha256"]="0"*64;self.rep.write_text(json.dumps(data))
        with self.assertRaisesRegex(ValueError,"segment size/hash mismatch"):
            verify_archive(self.root,self.rep)

    def test_wrong_member_digest(self):
        b,mode=self.files["nested/binary"];self.make_segment([("nested/binary",bytes([b[0]^1])+b[1:],mode)])
        with self.assertRaisesRegex(ValueError,"compressed digest mismatch"):
            verify_archive(self.root,self.rep)

    def test_wrong_member_mode(self):
        b,_=self.files["nested/binary"];self.make_segment([("nested/binary",b,0o644)])
        with self.assertRaisesRegex(ValueError,"compressed size/mode mismatch"):
            verify_archive(self.root,self.rep)

    def test_archive_path_traversal(self):
        self.make_segment([("../escape",b"x",0o644)])
        with self.assertRaisesRegex(ValueError,"unsafe path"):
            verify_archive(self.root,self.rep)
        self.assertFalse((self.base/"escape").exists())

    def test_segment_path_traversal(self):
        data=self.valid();data["segments"]["test"]["file"]="../test.tar.zst";self.rep.write_text(json.dumps(data))
        with self.assertRaisesRegex(ValueError,"unsafe path"):
            verify_archive(self.root,self.rep)

    def test_missing_direct_and_bad_member_list(self):
        data=self.valid();(self.root/"direct.txt").unlink()
        with self.assertRaisesRegex(ValueError,"missing/nonregular"):
            verify_archive(self.root,self.rep)
        data["members"].pop("direct.txt");self.rep.write_text(json.dumps(data))
        with self.assertRaisesRegex(ValueError,"representation membership mismatch"):
            verify_archive(self.root,self.rep)

    def test_restore_existing_or_original_destination_refused(self):
        self.valid();dest=self.base/"already";dest.mkdir();(dest/"sentinel").write_text("unchanged")
        with self.assertRaisesRegex(ValueError,"restore destination must be fresh"):
            restore(self.root,self.rep,dest,["nested/binary"])
        self.assertEqual((dest/"sentinel").read_text(),"unchanged")
        with self.assertRaisesRegex(ValueError,"restore into original archive forbidden"):
            restore(self.root,self.rep,self.root/"new",["nested/binary"])
        self.assertFalse((self.root/"new").exists())

    def test_symlink_direct_refused(self):
        self.valid();p=self.root/"direct.txt";p.unlink();p.symlink_to(self.rep)
        with self.assertRaisesRegex(ValueError,"symlink or escaping path"):
            verify_archive(self.root,self.rep)

    def test_duplicate_json_refused(self):
        self.valid();self.rep.write_text('{"version": 1, "version": 1}')
        with self.assertRaisesRegex(ValueError,"duplicate JSON key"):
            verify_archive(self.root,self.rep)


if __name__ == "__main__":
    unittest.main()
