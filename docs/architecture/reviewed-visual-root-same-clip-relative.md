# Separate same-signed-clip native decoded visual-root comparison

The existing strict absolute identity-bind visual root and independent
rolling sole gates remain unchanged. An actual old-Move X/Y run rejected
both (336 basis-component failures in the absolute root gate, genuine
vertical contact about 51 mm against a 3 mm limit). Neither result is
relabeled as a pass.

A distinct comparison can verify that adding visual X/Y translation does
not alter a signed clip's actual **decoded native** basis. The historical
d43 baseline probe independently decoded the exact signed no-X original
Idle/Move/Air through the actual native Ozz path (99 standalone samples,
200 state/blend samples) and the exact X/Y old-Move variant (200 samples).
All three historical source files omit rotation tracks for the named root
and its armature parent; the signed source model bind is exact identity.
The small actual decoded basis deviation is already present in no-X
sampling, not added by X/Y. The probe measures the no-X decoded reference
before it compares the actual presented X/Y trace.

The independent checker
`native/authoring/character/verify_reviewed_visual_root_relative.py`
requires explicit old baseline/variant, actual raw trace, exact native
editor and kernel binaries, exact native CPU probe executable and original
probe JSON, prior absolute and independent rolling-sole receipts and the
actual native execution receipt. All hashes are supplied and checked.
It verifies the same complete source directory members (51 preserved
baseline files / 54 variant files in this actual case), exact same
runtime/material/foot contracts and three signed Move source clips, and
descriptor semantic difference limited to X/Y. The actual root/parent
hierarchy is independently derived from GLB and source track absence
verified directly.

The checker reruns the actual native CPU probe and requires **byte-exact**
deterministic JSON against its prior receipt. It separately replays the
original absolute and rolling sole verifiers and requires their entire
measured results (including failures) match prior receipts. Only after
these checks does it perform the same visual-root evaluation using the
independently decoded old reference basis in place of the absolute
signed-bind basis. The original **2e-6 matrix/translation comparison**
is unchanged; actor position and world composition, held phase/cadence
and actual independent signed X/Y expectations remain unchanged.
Real relative basis drift still fails. A probe with missing samples,
wrong source or raw trace SHA, changed old-vs-X/Y basis, mismatched
receipt bytes or actual differing root/parent basis cannot pass.

Use the CLI `--help` for the explicit paths and required SHA inputs. This
is a separate diagnostic comparison, not an acceptance override. An
exit0 means only that relative visual-root comparison passed; explicit
absolute-root, sole-contact and no-admission fields remain in the receipt.
A new fullrun with explicitly authored root identity tracks requires its
own exact signed source/decoded no-X oracle; the old absent-track oracle
must not be silently reused.

## Actual old-Move proof (same d43 immutable native execution)

Actual independent CPU probe executable SHA
`d69009e2da1cc5b616f27146d6b7bf96c9048aa5580a74b307f4437d37ec6f63`.
Independent replay deterministic stdout byte-exact SHA
`72332870ca19c1d33c51af5b7d550c7f59c55a89d5b1296b6d81337061327a58`.
Actual relative comparison exit0, exact public-safe aggregate receipt SHA
`03664208afcf43cb0258265c787323debf512e39eba6d72eff8e45a75c363234`
(adjacent report JSON), actual relative basis deviation 1.4551915e-11,
root/parent model matrix max component error 2.7936504e-9, no held root
motion, actual actor and world composition still within their strict
original precision limits.

The actual **absolute gate remains failed (336 component failures)** with
exact prior receipt `bcb5e164...`; actual **rolling sole remains failed**
with exact prior receipt `f79a9fdc...`, real vertical mismatch
51.447584/51.473232 mm. No new gait/production/artist approval. No GPU
rerender was performed for this CPU independent comparison; the actual
presented trace came from the earlier exact native X/Y run.

Synthetic CPU sensitivity CTest
`fate_native_reviewed_visual_root_relative` is independent of actual
old-Move evidence. It proves a deliberately offset decoded baseline
does not rewrite a strict absolute rejection, genuine changed root/parent
basis still fails, and missing/forged reference, wrong provenance or
coverage refuse. Existing absolute and rolling sole Python source hashes
remain exact from their prior implementation.
