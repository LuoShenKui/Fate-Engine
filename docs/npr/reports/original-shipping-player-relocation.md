# Actual shipping player: original signed scene, owner-only relocated bundles

This gate verifies the separate player executable from engine commit
`69bb920f`, not an editor executable renamed in the package. It uses existing
portable bundle staging and supported shipping player bundle check/smoke
commands. No new shipping diagnostics or authoring entry points were added.

The original physical B25 character is an owner-internal native-cooked
original with redistribution explicitly disallowed. The second package has
a separate, genuinely native-cooked B10 original character, with original
GLB and native cook provenance unchanged. For the static peer, an explicitly
authored copied material profile omits only the physical garment driver;
its material file is freshly digested. The peer is placed using the explicit
ground-snap authoring action, not a silent runtime adjustment. This is
private owner-only functional validation, **not distribution permission,
a production installer, signed release, hardware FPS, or artistic approval**.

## Reproduction (private project staging only)

Prepare a disposable full copy of an eligible original signed Project.
Use the exact built player and adjacent World Kernel:

```bash
python3 -I native/stage_native_project.py \
  --root "$DISPOSABLE_SOURCE" --project "$SOURCE_PROJECT" \
  --runtime "$PINNED_PLAYER" --kernel "$PINNED_KERNEL" \
  --output "$NEW_STAGE" --verify --owner-internal-original
mv "$NEW_STAGE" "$RELOCATED_BUNDLE"
mv "$DISPOSABLE_SOURCE" "$DISPOSABLE_SOURCE.hidden"
"$RELOCATED_BUNDLE/bin/fate_native_room" --check-bundle --receipt "$CHECK_RECEIPT"
env FATE_NATIVE_RENDERER=vulkan LP_NUM_THREADS=1 FATE_NATIVE_SMOKE_GAIT_PHASE=1 \
  FATE_NATIVE_SMOKE_SOLE_TRACE=1 FATE_NATIVE_SMOKE_SOLE_MATERIAL=Fate_BaseBody_Neutral \
  FATE_NATIVE_SMOKE_STREET_CAMERA=orbit-wide FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE="$NEW_PRIVATE_CAPTURE_DIR" \
  FATE_NATIVE_SMOKE_STEREO_CAPTURE=1 \
  "$RELOCATED_BUNDLE/bin/fate_native_room" --smoke-bundle-headless --receipt "$SMOKE_RECEIPT" > "$RUNTIME_LOG" 2>&1
python3 native/authoring/character/verify_original_shipping_player_bundle.py \
  "$RELOCATED_BUNDLE" "$DISPOSABLE_SOURCE" "$PINNED_PLAYER" "$PINNED_KERNEL" \
  "$CHECK_RECEIPT" "$SMOKE_RECEIPT" "$RUNTIME_LOG" "$NEW_PRIVATE_CAPTURE_DIR" "$NEW_PROOF_RECEIPT" \
  --reference-log "$ACTUAL_SINGLE_ORIGINAL_RUNTIME_LOG"
```

For the two-actor package add `--pair` to the verifier. This additionally
requires the signed peer ID and twelve exact owned dual-eye same-GPU-frame
results. The verifier checks that the old source path is absent, exact closed
manifest and file digests, unchanged private native-cook license/provenance,
no source or editor tools packaged, exact pinned shipping player/kernel bytes,
actual check/smoke receipts, actual 168 Vulkan submitted frames, the unchanged
strict original physical/orbit/sole gate, and byte-identical primary reference
traces when provided.

## Actual exact player artifacts

- Executable SHA-256 `6e3230c772397233d46565c43b606bbc263441e8ea43f8cd9ee81bd0b03bba16`
- World Kernel SHA-256 `172bd814db52e2211aad78c6d4c7d379019ebf39184f3546de04c56def012bda`
- Stage tool SHA-256 `84e7120a9f98b2523a1c506307e3a3ec4106c3007873d597175259edb1f2723b`
- Native original B25 primary GLB
  `f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d15d785422f1`
- Actual native-cooked B10 distinct peer GLB
  `0b295b7f8f379e082404045e160ef007ead27c45bf862fe96aaadef452372a74`
- Peer static signed material
  `726b5ff728451e4ecfaad9752e7aa5283bfb4cb6bfbe388cf8f1be11fa3eea0a`

The actual original single package has 48 verified entries, the dual
native-cooked package has 52. Each contains just the runtime closure and the
canonical two executable files in `bin/` (plus manifest); no source/tool
files. Both have the exact original private-owner validation purpose and
their actor manifest redistribution fields remain false. Original private
asset files were never changed; disposable copies were relocated/hidden.

Negative controls performed on exact shipping player/package policy:
- Ordinary redistribution staging of an eligible original and owner-only
  staging of the uncooked restricted authoring-candidate peer both rejected
  with `Asset explicitly disallows redistribution` and no output.
- Actual player denied `--editor` and `--capture-head-360`; no capture
  output created.
- A one-byte modified GLB in a disposable package copy was rejected by
  actual player integrity with later Project/World/graphics stages not run.
  Failure receipt SHA `b759bb1a3596963b89bd49c1375ca89a1b625f4616363285bc8d666983967940`.
- The independent verifier rejected visible source and tampered file even
  with earlier positive runtime receipts provided; no accepted proof written.

## Actual original shipping package result

- Project descriptor `8f3dd444a0dd81fabb98ae482856447095bb3ec0575dbc35bd0ffd0b66752c40`
- Manifest `11240dc4e3050e7d200dbfb605c0eab7ae9cbb30321e78987125d8b04eb5cc05`
- Actual check receipt `726fedbdd63ceb0a4d2079f7e236b12deba2a0eb23fe004bfd08347f2887ac4d`
- Actual smoke receipt `3bd56daaf6f0c8e2498fa5ac473e0d6ad51ceb80f3d30f0f11cb5eccb26e45a7`
- Native log `1d363fc408cefce0191c279a5b344f2d655d1b62d343fa695c0b5b1b3a07bf2d`
- Native mono raw `a726e0de8b93d1264b0a6f3a6b57c80e99b508d27dc0ea65732bc6770b75c77d`
- Native stereo raw `38ae26c34a3f32d0d2abc8028b7c8299e1cfbb276c0e7cfb074ed9d8f816ca6a`
- Comprehensive verifier receipt `ff1cef0297cef6735eafebcedfc65773b06a62884ceae7f1b97e4e735bb80dd3`

Actual player integrity, Project closure, Rust World Kernel and Vulkan smoke
passed. Actual 168 submitted logical frames and 336 cloth ticks, 385.027605°
continuous camera sweep, 12 mono and 24 independent-eye images match the
previous verified original editor-runtime reference. All seven primary trace
kinds are byte-identical (`SupportSolve` 336 rows, other six 168 each).
The raw mono and stereo raster streams are also **byte-identical** to the
prior original B25 actual editor-runtime reference. The numerical original
physical receipt is exact to historical accepted B09 wide baseline.
No artistic or production installer acceptance is implied.

## Actual dual-original shipping package result

- Grounded authored peer placement XYZ (0, -0.17, 1.4), yaw 45°.
- Private source tree hidden before actual player check/smoke.
- Project descriptor `bdadba7124a0b970f16820f65726d1d5d0fc99e79acbc816495316de7823a623`
- Manifest `6878e8b2aa640970715a2b43849e69f8843361a81850117371ab98487fb76f9f`
- Actual check receipt `6d6d4766a6eb1e213de290bb891220e7200870aa8398f292e044013b28819725`
- Actual smoke receipt `877e654a96dffceab7deb208e2e939202e609c95bc65a296c022de1be396629d`
- Native log `22b27a343204293eb5cee028fc5e8020114088eb761f166bd27404dddcc81742`
- Native mono raw `70a14e02170f3ab44ced653d5788c1389edb61494b5b80e1ee33036157954b90`
- Native stereo raw `2ef271727d2bde3bf7a25d39f4cb314bb8492bf4a63978e7fede5ddcba8c40c7`
- Comprehensive verifier receipt `6c1e8de6a5874b53d772053557d0cc1a97e13be977844e26d66e38fda4169dd9`

Actual two-cooked-actor player integrity, Project closure, World Kernel,
Vulkan smoke all passed. Strict 168/336 original physical/sole thresholds and
historical original numerical metrics retained. Actual camera 385.027605°,
12 mono and 24 binocular captures (all twelve owned dual-eye same-GPU-frame
results exact). All seven primary gameplay, camera, cloth, contact and
support trace kinds were byte-identical compared to the single shipped
player. The two-actor image stream differs, as expected for a different
composed scene. Static peer identity is verified; peer routed gameplay,
physics, full art acceptance and installer deployment remain open.
