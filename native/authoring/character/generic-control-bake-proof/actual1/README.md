# Generic control-to-deform bake actual proof 1

Actual Blender 4.3.2 headless one-thread first create EXIT0, independent cold
EXIT0. Three separately editable synthetic control Action source copies
(arm, tail and forked wing) and three independently baked neutral-based
deform Action copies, using explicit real LOCAL/LOCAL full XYZ Copy Rotation.
All 27 actual key/midpoint source-vs-baked evaluations and all 25 deliberate
negative cases passed the specified acceptance/rejection tests. Source and
baked full bone matrix rows and all actual evaluated skin vertices are
preserved in each raw bake/receipt.json. Original source, plan, GLB, and
neutral receipt hashes were rechecked unchanged. The expected missing-target
negative emitted a Blender dependency warning; it did not represent a
positive source failure.

No native Cook, native runtime test, signing, continuous/hold evaluation, or
production art acceptance. All synthetic .blend files are retained separately,
not included in this source-only archive; exact hashes and byte counts in
the report. Raw JSON receipts and plans are byte-exact. The two included logs
replace only local input/output path prefixes; exact original log hashes in
report. Reproduction command and exact source contract are in
ARTIST_GENERIC_CONTROL_BAKE.md and test_artist_generic_control_bake.py.

## Independent evidence review

Independent QA rehashed all six actual Blender source/baked files and the unchanged neutral inputs, all action plans, receipts and unsigned motions. It recomputed each of 27×18 model-matrix comparisons and 27×54 actual skin rows from the actual numeric witness; maximum source-to-baked matrix difference 2.384185791e-7 and skin difference 3.576278687e-7 m. It also independently reconstructed the exact 54-vertex exported GLB correspondence and named-joint inverse-bind LBS at all 27 samples (max 2.0301491e-7 m), and independently evaluated native-format quaternion nlerp/FK (Python only, not native runtime, max 2.2245563e-7). All 25 unique negatives and independent cold records verified. Proof archive SHA256 `6f1babbb3f4c83a3a40f97e6844e86470af429e6a983fdca8cf3e9c4e8ba6d65`; no private absolute paths or binary/source assets published. No continuous-animation, native runtime/signing, rendered art or product acceptance.
