# Actual e7ec887 reviewed static scene asset revision

The previously failed 267 test compile was corrected using the existing UTF-8 Open path API; actual e7ec887 all native targets now compile. This is an independent component-specific positive during the larger 83-test run, **not a full-suite success**.

Actual native CPU 0.41s and real SDL/Vulkan 2.99s both passed. Existing ordinary instance ID/position/yaw/scale/color/shadow/collision mode and unrelated rows unchanged under reviewed same-bounds mesh replacement; differing fitted bounds refused for mesh collision, allowed visual-only without collider; explicit old/new manifest/runtime digests, partial/stale source after Apply/ordinary move/Undo/Save refused; unrelated spawn draft preserved; real viewport ready, Undo/Redo, save/cold reopen. Repository-owned deterministic fixture (12 files), only staged Recipe bytes changed as expected; original/candidate source assets exact. No production signature/art approval.
