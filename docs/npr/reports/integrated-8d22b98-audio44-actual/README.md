# Door AudioAsset v1 focused integration: actual failure retained

Exact source `8d22b98c38d47968c4e0aae6d289a06f7ba4d9a8`, tree `be9f1387e933aef30ba3436e05290c1ed877614e`. Existing disconnected pinned Linux build cache; no private fixture keys, repository-owned generated test fixtures only. **Actual build EXIT 0: 23 targets, 26 artifact hashes. Actual focused CTest EXIT 8: 43 passed, one failed, no skipped or unrun tests, exact 44-member JUnit membership, 56.15 seconds (13 graphics).** This pin is not a green integrated acceptance.

Registered tests: 160, of which 116 explicitly unselected. Retains 25 prior selected 362 tests; 23 prior selected tests are explicitly not selected. No full suite, separate optional direct diagnostics, or Rust soak claimed. The previous v2 overlay actual regression and old Trigger/Door tests passed within their retained scope. Native shipping player boundary passed. No physical audio device, hardware Metal/Windows, visual or production character acceptance claim.

## Actual evidence and retained failure

* `fate_native_door_audio` PASS (0.01 s): actual no-device PCM proof. `fate_native_door_audio_asset` PASS (3.22 s): actual native signed asset loader and closure tests.
* `fate_native_vulkan_door_audio_asset` **FAIL** (3.96 s): its earlier actual signed Rust/Jolt OnUsed enter/leave PCM, denial, held edge and cold-restore silence substage printed PASS; actual staged bundle checked 12 file hashes and exact dependency closure, but its subsequent relocated executable smoke exited 1. The relevant actual Vulkan output was:

```text
Reviewed Door audio OnUsed,side_door,open
NativeTriggerDoorAction,zone_ui,OnEnter,side_door,OnUsed
NativeTriggerDoorAction,zone_ui,OnLeave,side_door,OnDenied
Open-door character probe failed: feet y=0.275624, z=1.95
Door state, collision, or GPU pose synchronization failed.
```

This is consistent with a suspected fixture placement/range contradiction. It is not proof of the root cause or a passing relocated audio fixture. Preserve the production interaction range and smoke acceptance thresholds; only a precise fixture correction and new actual pinned rerun can establish resolution. Frozen 369 was not modified or rerun. All subsequent selected tests also executed, including Trigger door-action UI; the failed actual log is retained.

## Preservation and budget

The old 293 archive and exact compressed 357/362 archives were verified before and after. Build checkout fsck was green before and after switching to the exact pin (matching actual log digest below). All 26 new artifact hashes and tracked source remained exact after actual execution. No new output archive or repin performed in this phase.

| Storage checkpoint | Free bytes |
|---|---:|
| Before build | 2,503,806,976 |
| Build low-water | 2,334,167,040 |
| CTest low-water | 2,309,054,464 |
| After all 44 actual tests | 2,475,106,304 |
| Safety floor | 2,147,483,648 |

Read-only output budget: 26 files, 345,989,577 logical bytes and 346,054,656 allocated bytes. Nine are byte/mode-identical to previously archived outputs (88,793,088 allocated); 17 unique outputs require 257,261,568 allocated bytes uncompressed. A compressed all-26 archive estimate of 122,629,902 bytes is **not yet an actual archive**. A Python test-fixture-only revision should reuse the existing native ABI outputs if the new pin changes no native compilation/configuration inputs; compare exact source diff and Ninja dry-run/dependency graph first and retain complete output hashes. No such rerun is claimed here.

## Evidence bindings (SHA-256)

| Evidence | Digest |
|---|---|
| Configure-only receipt | `85cca07b9112009c60522d832eba98c4014a5b1973aaa4ba6d46d63f988c2a37` |
| Configure log | `9f514ad0c54981c3d1467995148ddd47fa6b3815c30630d0315bbc846bd89b72` |
| Configure CTest registration JSON | `17f455c57adad0516c3d1d22ee7b7fd8849967b4aad3b57d91b10c94b7f84e8e` |
| Exact source selection runner | `ea2d964257cfd006f1293715f8f7d310d95a720bc4e9cfbc3150a7093b811e83` |
| Exact focused selection plan | `8ba879ad45b30ddb15eb01cebfcdab060edcb0b505c3617263332578b6ac2928` |
| Actual build log | `d0a0afdf3a658690355e6786d83630e426a79645176324ad551c35d8b5296087` |
| Actual CTest failure log | `4be9a9c6b2a6725d3e81f19ade275fcba350b15baa79afb6e3814d78af997da1` |
| Actual CTest JUnit | `e04b3a3baac6f126d29985be893ef2de7a800ecbec180aa520c0af0321a5e221` |
| Actual CTest verbose log | `cab9f0d6959646c8fcede763380253c887feee44ccfd903fb21a8cf5ed6d28bf` |
| Final private phase receipt | `51dee2ed2a96500c7cdf895303b472ce8b527f4f7993beffa52eb0b43dbe9ee0` |
| Sanitized focused failure receipt | `b0b680775a1cd02fec1955e5022db5e00633cda48c00752b1a84c36f539423d6` |
| Build checkout full fsck before/after pin | `9f87215d7b5f95035d636f18d9f999f1418ee6b65a25058cf20ee14a4a46dc69` |
| Native editor | `80757bb6aeacbb58387ef6566494a813a3151316288a368d7fa0b7a070ceedc5` |
| Shipping player | `c0018bd7328402f67bda6dd20e74b2f9810690a62d9e9bfb16a81ad57735e578` |

The companion sanitized receipt lists all 44 actual test names and statuses, 26 output hashes and explicit unselected names. No private paths or raw test assets are published.
