# Door audio v1: shipping fixture correction

The exact integrated source `8d22b98` selected 44 tests; standalone audio and the signed AudioAsset CPU gate passed. The new Vulkan AudioAsset test failed in the actual relocated player. Its log recorded:

```
NativeTriggerZone,zone_ui,enter,0
Reviewed Door audio OnUsed,side_door,open
NativeTriggerDoorAction,zone_ui,OnEnter,side_door,OnUsed
NativeTriggerZone,zone_ui,leave,0
NativeTriggerDoorAction,zone_ui,OnLeave,side_door,OnDenied
Open-door character probe failed: feet y=0.275624, z=1.95
Door state, collision, or GPU pose synchronization failed.
```

The raw CTest verbose log SHA256 is `cab9f0d6959646c8fcede763380253c887feee44ccfd903fb21a8cf5ed6d28bf`; the original failure remains valid historical evidence. The signed CPU route does not jump; its previous side hinge `x=5.7` was sufficient. The real 132-frame shipping smoke jumps at frame 12. The existing actual Trigger/Door editor fixture (`native/tests/native_trigger_zone_editor_fixture.py`) documents that this same x=5.7 side hinge causes an ordinary airborne OnLeave interaction distance denial at 1.62093 m, and uses x=3.6. Both existing shipping Trigger/Door action tests in this exact run logged accepted OnEnter and OnLeave. The new audio fixture had inadvertently reused the CPU-only hinge coordinate.

The correction adopts the already validated shipping fixture's x=3.6 hinge only; the existing trigger center, extents, stable IDs, two action links, original primary Door, actual player movement, Rust authorization/range, physical probe and audio checks remain unchanged. No engine or test assertion changes. Both CPU and relocated Vulkan AudioAsset gates must be rerun on the corrected exact fixture. This receipt documents diagnosis and source correction only; it does not claim the repaired test has passed.
