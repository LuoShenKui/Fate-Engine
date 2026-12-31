# Editor repair candidate: actual incremental fixed 5881cb2

Exact source `5881cb2636023d47ec8470d66daeaffc36b61e95`, tree `698d561b6b3752bd1bb55dc0bd432526d6a424f1`. Against prior376 only four native translation units changed (two editor/authoring implementation and two SDL tests), plus prior report; no header, CMake, lock, or test-scope change. Same configure membership 54/167 selected, 30 named targets, 2 prior exact asset fixture keys, zero missing. Ninja dry-run observed CMake generator recheck; real incremental build executed on same cache and **EXIT 0**. 33 exact output hashes and shipping Player editor-symbol boundary passed. No mixed stale ABI or fixture substitution.

First actual targeted rerun of all three prior failures: **2 pass, 1 fail, EXIT8**, 10.66s. Then actual full original54 exact (unchanged) selected membership: **53 pass, 1 fail, 0 skipped, EXIT8**, 92.94s,16 graphics and 1 original_creator. Overall candidate remains unaccepted.

| Actual test | Targeted | Full |
|---|---|---|
| `fate_native_edit_eye_overlay_order` (prior SIGSEGV) | PASS | PASS |
| `fate_native_vulkan_door_audio_editor` (prior focus/typed manifest failure) | PASS | PASS |
| `fate_native_vulkan_eye_overlay_order_ui` | FAIL | FAIL |

The Eye SDL test now fails a precise actual draft-row input assertion: active visible rank and proposed numeric rank differ. Preserve raw logs of both executions; no lowered criterion, hidden retry or claimed UI success. Subsequent live-edit fix proposal is not included in this pin or its evidence.

Source/fixture unchanged, exact prior293 mixed205/required62 verified postbuild and final, new33 output hashes verified final. Prior failed376 all33 durable archive preserved; no old original manifest change. Workspace floor2,147,483,648; actual build low2,253,893,632, targeted low2,253,746,176, full CTest low2,253,565,952. Separate TMPDIR/TMP/TEMP actual confirmed, tmp floor134,217,728; build low261,787,648, targeted416,370,688, full301,293,568. No guard tripped. Separate Rust tests/soak and optional directs deferred,113 registered unselected. No art/product/real device/audio hardware acceptance.

Raw receipt SHA-256 `9c7f251425b74516495254d07043f9c65a50683360c9b1c7c81a8807b5bd7d22`; configure `887a990d6b2d882a0f771a978be6f650c065051fd61dae7063efea966fd8d944`; build `6a0ee001126fed7dc58ed1f349f9583dbce8f4f0e96b295804ec15b9a32ea5fc`; targeted `d5f45ec8aa228ae77a5f1e8461829cbd1d586a0cf594d382a2fc5b76f2e3a135`; targeted JUnit `9c1a0ac4a3b50cbe0c8b12c6b9e907036e4fb80f5b2ca22ed190f462f78fde20`; full CTest `1d1ef7ca43bb4478a2774ad5b716e45093cbaf2ec2afee8465eeb8a557f0f14f`; full JUnit `c1ca9cca323f63f3dbd05cf57bf6c31b223472204345f092fb8408357c919ee0`. Exact test statuses, artifact hashes and scope recorded in path-free receipt.
