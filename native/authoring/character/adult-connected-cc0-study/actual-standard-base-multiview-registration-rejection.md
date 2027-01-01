# Actual Standard Anatomy Base v0: multiview registration rejection

## Scope

A bounded, read-only technical experiment evaluated whether an existing
artist-provided drawn multiview target could reliably initialize a subsequent
anatomical shape-fit on the unmodified continuous CC0 Standard Anatomy Base v0.
This was not an art or production admission test. No target 3D shape was inferred.

The actual Blender 4.3.2 extraction completed with exit 0: the pinned Base
raw mesh geometry was independently checked unchanged, and ten actual source
surface landmark witnesses were recorded. Selected raw topology points and
manually inspected level-2 evaluated surface rays were distinguished. The
immutable Base and target were preserved; no mesh deformation, new candidate,
new rendering, rigging, or export occurred. Private target pixels, landmark
positions, source correspondences and identity information are excluded here.

## Actual registration outcome

Each view was fit independently with a bounded weak-perspective camera:
yaw, pitch, roll, isotropic scale, and image-plane translation. Four tentative
calibration anchors per view included partially occluded evidence. Additional
contours were withheld; these are approximate view-dependent artistic landmarks,
not asserted identical physical points. The exploratory gate required anchor
RMS/max <=5/8 px, held-out RMS/max <=8/12 px, no camera parameter bound reached,
and yaw sensitivity <=10 degrees when the low-confidence anchor was omitted.

| View | Calibration RMS/max (px) | Held-out RMS/max (px) | Camera at bound | Exploratory gate |
|---|---:|---:|---|---|
| Front | 5.24 / 7.32 | 34.81 / 51.57 | Yes | Reject |
| Three-quarter | 6.16 / 9.01 | 22.24 / 28.53 | No | Reject |
| Profile | 9.19 / 12.81 | 16.18 / 21.94 | Yes | Reject |

All three fits failed the declared exploratory gate. Omitting the low-confidence
anchor changed fitted yaw by approximately 6.6, 5.0, and 0.0 degrees respectively;
this did not resolve the failures. The profile solution remained camera-bound.
Choosing an alternate actual local source support point for the mouth also did
not repair the fit.

## Decision

Do not use these registrations as automatic deformation constraints. The
residuals combine source-to-target shape differences with uncertain drawn
viewpoint, occlusion, expression and artistic landmark correspondence. They
do **not** demonstrate that the desired stylization is anatomically impossible,
nor that a different independently validated registration could never work.
There is no reliable reconstructed target 3D or accepted shape endpoint.
Preserve the actual anatomy Base and editable artist handoff; continue only
with genuine artist-controlled shape edits or independently validated fitting
constraints, followed by geometry and matched multi-angle visual review.
