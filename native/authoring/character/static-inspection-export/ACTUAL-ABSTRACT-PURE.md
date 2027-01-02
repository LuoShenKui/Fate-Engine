# Measured static inspection exporter: actual abstract Python tests

- Tested source: `11693803c5c4ee43751483e7efb7fc79533e4af7`, tree `10c90dc6d749dc69bacd612597eaf9a6f56c4fe0`.
- Actual independent run: extract all four exact files from that Git tree into a new isolated directory; run `PYTHONDONTWRITEBYTECODE=1 python -B test_static_inspection_export.py -v`. Check all four source hashes before and after. No repository or input mutation.
- Exit 0; **3/3** actual abstract pure Python test groups, 0.007 s. Raw stdout/stderr log SHA256 `60580359d676b664aad9cd2ea904f0faa7b05c19245ba740f68300c869f9e00c`; exit record `9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa`; four-file SHA manifest `f57ee8232642771aebf3620d5925144e3780e029b9bb7c17bd43ee38047a01e4`.
- Source SHA256: serializer `95456ddbb28520ab5487bd0e38a97cbe0ac3aa9574c4381420f8c311d44d5594`; tests `4a8db37df3f3e32fe03357264e56b9724eb18dda1221702129e468302579d48b`; Blender capture helper `82848e4cdcf3cc63a331f2265c5d0b41dfc5262a162feff1ff5cdb22b2aa830c` (not executed); README `3bf4df589b543450f2d9169444e74a1aed12915a1f687b1f7cef368c4e2a0e62`.

Actual log:

```text
test_refusals (__main__.Test.test_refusals) ... ok
test_seam_mirror (__main__.Test.test_seam_mirror) ... ok
test_specific_geometry_and_crc (__main__.Test.test_specific_geometry_and_crc) ... ok

----------------------------------------------------------------------
Ran 3 tests in 0.007s

OK
```

The seam/mirror group checks the reported seam-split vertex count (5), decoded mirrored second stored position (native Z approximately -0.1), the three identity node dictionaries and the actual attribute names. Independent emitted index-stream equality and winding verification remain separate. Refusals include duplicate image bytes, incomplete explicit mask, invalid position/normal, wrong pin, invalid PNG, correctly re-pinned corrupted CRC, conflicting position for one source vertex ID, and disconnected selection.

Earlier in-memory attempt on these same source bytes had an invocation defect: unittest found zero tests (exit 5) because the test module had not been registered as `__main__`. Correcting only the launcher yielded actual 3/3 exit 0; neither historical invocation could persist raw files in that read-only turn. The independent direct-script invocation above retains its actual log and exact pins. No threshold or source change between runs.

**Scope:** abstract serializer only. No Blender source open, measured real L2 capture, private mask selection, actual human or iris data export, native CPU decode, GPU render, rig, animation, signing, Project admission or art acceptance. Those remain independent gates; no private source paths, coordinates or image bytes are included in this report.
