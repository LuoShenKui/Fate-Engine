# SPDX-License-Identifier: MPL-2.0
import contextlib
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zlib

from tools.npr_unity import accept
from tools.npr_character_fixture import run as character

ROOT = Path(__file__).resolve().parents[1]
# CI may use a shallow checkout. Always test the committed host in that checkout.
BASE = accept._git(ROOT, "rev-parse", "HEAD").decode().strip()


def _png(w, h, sample):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = (b"\0" + bytes([sample]) * w * 4) * h
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


class UnityHarnessTests(unittest.TestCase):
    def test_real_host_stages_at_exact_baseline(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp) / "stage"
            with contextlib.redirect_stdout(io.StringIO()):
                accept.stage(ROOT, BASE, out)
            evidence = accept._stage_evidence(out)
            self.assertEqual(BASE, evidence["commit"])
            manifest_original = accept._git(ROOT, "show", BASE + ":" + accept.ADAPTER + "/package.json")
            self.assertEqual(json.loads(manifest_original)["dependencies"],
                             evidence["originalAdapter"]["dependencies"])
            self.assertEqual("staged; Unity not run", evidence["status"])
            p = out / "project"
            manifest = accept._read(p / "Packages/manifest.json")
            self.assertIn(accept.ID, manifest["testables"])
            self.assertEqual("17.4.0", manifest["dependencies"][accept.URP])
            self.assertIn("com.unity.entities", manifest["dependencies"])
            self.assertEqual(set(accept.LABS),
                             {name.parent.name for name in (p / "Assets/FateNprHostLabs").glob("*/*Lab.cs")})
            path = p / ("Packages/" + accept.ID + "/Shaders/ProgrammableCel.shader")
            original = accept._git(ROOT, "show", BASE + ":" + accept.ADAPTER + "/Shaders/ProgrammableCel.shader")
            self.assertEqual(original, path.read_bytes())
            path.write_bytes(original + b"\n")
            with self.assertRaisesRegex(ValueError, "Staged input changed"):
                accept._stage_evidence(out)

    def test_no_editor_has_no_evidence_pass(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            cmd = [sys.executable, str(ROOT / "tools/npr_unity/accept.py"), "edit-mode",
                   str(out / "impossible-editor"), str(out / "absent-stage")]
            result = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True)
            self.assertNotEqual(0, result.returncode)
            self.assertFalse(list(out.glob("**/*summary.json")))

    def test_edit_mode_requires_all_module_classes_and_passes(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "editmode.xml"
            root = ET.Element("test-run", {"result": "Passed"})
            for name in sorted(accept.SAMPLE_TEST_CLASSES):
                ET.SubElement(root, "test-case", {"classname": "Fate.Rendering.Anime.Tests." + name,
                                                  "result": "Passed"})
            ET.ElementTree(root).write(path)
            self.assertEqual(len(accept.SAMPLE_TEST_CLASSES), accept.enforce_edit_mode(path))
            root[-1].set("result", "Skipped")
            ET.ElementTree(root).write(path)
            with self.assertRaisesRegex(ValueError, "incomplete"):
                accept.enforce_edit_mode(path)
            root.remove(root[-1])
            ET.ElementTree(root).write(path)
            with self.assertRaisesRegex(ValueError, "incomplete"):
                accept.enforce_edit_mode(path)

    def test_character_outline_needs_isolated_coverage_without_foreground_leak(self):
        good = {"exposedSilhouettePixels": 37, "coveredControlPixels": 22, "leakedPixels": 0}
        self.assertEqual(good, character.require_outline_probe({"outlineProbe": good}))
        for invalid in ({}, {"outlineProbe": True},
                        {"outlineProbe": dict(good, exposedSilhouettePixels=0)},
                        {"outlineProbe": dict(good, coveredControlPixels=0)},
                        {"outlineProbe": dict(good, leakedPixels=1)},
                        {"outlineProbe": dict(good, leakedPixels=False)}):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                character.require_outline_probe(dict(invalid, changedPixels=[20_000]*3))

    def test_graphics_requires_unique_coverage_active_gpu_and_deltas(self):
        with tempfile.TemporaryDirectory() as temp:
            out = Path(temp)
            path = out / "captures.json"
            report = {"unityVersion": accept.EDITOR, "api": "Metal", "mode": "rendergraph",
                      "complete": True, "pairs": []}
            for name, (w, h) in accept.PAIRS.items():
                for marker, suffix in enumerate(("off", "on")):
                    (out / f"{name}-{suffix}.png").write_bytes(_png(w, h, marker))
                report["pairs"].append({"id": name, "width": w, "height": h,
                                         "changedPixels": 30, "repeatDeltaPixels": 0})
            accept._write(path, report)
            self.assertEqual(12, len(accept.enforce_graphics(out, "rendergraph", path)))
            broken = out / "face-on.png"
            original = broken.read_bytes()
            broken.write_bytes(original[:-1])
            with self.assertRaisesRegex(ValueError, "corrupt|omits PNG"):
                accept.enforce_graphics(out, "rendergraph", path)
            broken.write_bytes(original)
            report["pairs"][0]["changedPixels"] = 0
            accept._write(path, report)
            with self.assertRaisesRegex(ValueError, "localized"):
                accept.enforce_graphics(out, "rendergraph", path)
            report["pairs"][0]["id"] = report["pairs"][1]["id"]
            accept._write(path, report)
            with self.assertRaisesRegex(ValueError, "cover"):
                accept.enforce_graphics(out, "rendergraph", path)
            report["api"] = "Null"
            accept._write(path, report)
            with self.assertRaisesRegex(ValueError, "graphics-disabled"):
                accept.enforce_graphics(out, "rendergraph", path)


if __name__ == "__main__":
    unittest.main()
