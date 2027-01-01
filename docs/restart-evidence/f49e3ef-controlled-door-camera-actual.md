# Controlled Door shadow receiver: actual 1x camera proof

- Source: `f49e3ef6ede4beed8fcbe05853ed95d798f376ec`, tree `07e60a1fb3d4903fafc5964c50d618e7a2b4f152`. Verified all 3445 tracked blobs and executable modes before/after. Only test camera and diagnostic code changed from 7bd30e7. Signed original fixture closure 48 hashes retained, Project `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6`. Technical fixture only; no new authored art.
- Dry: cached locked kernel, one scene test TU, one link. Actual build exit 0, 45.65s. Test `fate_native_vulkan_controlled_door_shadow_receiver` actual software Vulkan **1/1 PASS** (266 registered), 4.92s. No other CTest selected. Actual executable SHA256 `bb974df9c7c85132062261a55a47c9df8ebd2c25a713b76a332dc77c62f1e971`. Guards did not trigger.
- Both authoritative sealed Door states use the same actual light and geometry. Analytic floor prior/revised 25/807 (open tick1), 32/905 (closed tick38). Analytic Door visible/blocker/unblocked rows respectively 25/23/2 and 25/11/14. Bounds identical for old/baked/blocker-cast-off/dynamic in both states; completed legacy old/baked/blocker-off fit exact light/matrix/bias, 2048-square format102, one build.
- Independent actual raster results:

| tick/state | receiver core | expected/matched | blocker expected/matched | world outside | world cast | actor core |
|---|---:|---:|---:|---:|---:|---:|
|1 open|5701|3578/3578|3578/3578|316642|747|27|
|38 closed|6148|1886/1886|1886/1886|316071|926|449|

Both states: baseline bad, unexpected, brightened, world bad, actor bad, alpha bad all zero. Original thresholds unchanged. Actual prior 7bd30e7 open world_cast8 <16 failure retained; old cf4c6b2 fit failure and earlier strict/close-camera failures not rerun or retroactively passed.

Private archive 17 file records, complete stream including embedded manifest matched independently fresh restore by SHA256/mode/size; actual raw log SHA256 `ddef427ad48121b7dff5877f99fe39f8cfc6ebd9f136bc406a96a2563ffc7436`, JUnit `f6cbbf6a3d58ad2c6677b61e0ec5f7a9d74f89dd7f3207eec1bee20dcfc1ca13`. Archive `3f34dcbef0f510c8a5646e8c8c1a00dc833e2583fed9615840d0e514ccb390d3`, manifest `dffdb1dc8641cc55a2d193245a5c6be00d5bcc592d22ef4a8d2360605ccb7b0d`, phase `9614e96878c17754cae9fbb961f2798d5a385acaa520aa64e24b473fa726a5d3`, receipt `9c34b76770b13efe1bf3f654cc53f8b0ee82fa5536e873a3410560d724fc627e`. Prior archive hash preserved; ten remaining prior native outputs directly rehashed unchanged.

This verifies only the controlled technical 1x named Door receiver/world cast and unchanged actor/alpha gates under the two tested states. Not general authored street, full signed Fidelity, 2x dynamic integration, OS window, hardware performance or artistic acceptance.
