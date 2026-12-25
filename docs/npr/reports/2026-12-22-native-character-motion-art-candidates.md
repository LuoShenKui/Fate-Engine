# Native character motion art: candidate report (not product sign-off)

Scope: original Fate native street, original CC0 Shino reviewed geometry, native renderer. No change to street assets.

## Source and build

- Motion composition: independent spring-owned branches remain on the authored 12 Hz exposure; leg support does not overwrite them. The published leg correction is validated against the actual authored spring-contact spheres and, if necessary, progressively retreats while preserving leg lengths. No forced changes to world-player input, camera, facial clock, authored orientation, or contact threshold.
- Optional root-motion influence and art bend preference: root translation/yaw response is bounded independently of world motion; true discontinuities reset from the actual input. Bend preference limits the unconstrained direction toward the authored pose, but body collisions and length remain hard constraints. Default values preserve prior behavior.
- Actual native art capture is independent of the camera-morph diagnostic: 12 selected 1280×720 frames, repeated same pose and camera; all captures match their hashes.
- Compact presentation controls: actual 720×460 viewport had shrunk to 704×52 with the light panel open. The bounded scrollable child yielded 704×199, lighting A/B 48→471 changed pixels, original threshold unchanged, and F8 revision 15→21 reversible pixels. Same staged project and original semantics. Desktop 891×540 baseline changed 2,944 pixels. Isolated repaired tests passed; the old 144-case run remains a separate source/fixture result.
- The continuous player speed is now optional, independent of clip-rate calibration; legacy 2.2 m/s and authored Sprint burst are retained. Exact focused CPU build 4/4; includes 3.0 m/s and fixed-step split regression.

## Functional walking candidate

At 15° and 25° bend preference with root-motion influence 0.05, six skirt and five rear/side author hair roots (30 links) are simulated; the fringe and frontal silhouette retain their authored shape. Both walk variants: 168 actual native frames, 134 held exposures, zero held hair/skirt updates, zero spring fallbacks and zero frames with published collision residual above 1 mm. Held sole drift median 4.0 mm (both feet), core maxima 29.8/37.5 mm; physics, camera and facial clock exactly match the preceding candidate. The 15° version is the selected walking art candidate, not a final artistic sign-off. Actual 720p comparison shows recovered bangs and pleated skirt silhouette.

## Continuous run candidates

The CC0 Mesh2Motion source revision 342da14956893dab0d2a4687588c2ce09f423e01 contains run-anime, run-female and jog. Each source hash and Git blob verified, retargeted to all 22 authored Shino humanoid tracks. The anime and female run had original endpoint differences 43.9° and 14.9°; append one 24 Hz source tick with the first quaternion, preserving every original key and no step larger than the original sampled peak. Jog seam <1°. No claim of source translation transfer: the importer currently uses rotation-only tracks. Run does not inherit the walking foot-window/stride values. Real native run posture and head/hair/cloth appearance differ by authored clip. Run foot contact, visual pelvis/root height, proper landing/idle transition and eventual independent package/hardware/artistic acceptance remain gated; a run may appear floating until vertical motion is authored.

Previous candidate with all 21 spring roots and unrestricted inertia was rejected due to hair/cloth overreaction, three spring fallbacks and three post-skin collision frames; the walking correction does not imply those rejected profiles passed.

No remote push, no Mac, no artistic or product sign-off.
