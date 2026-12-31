# Fixture camera calibration — source-only, no GPU acceptance

The original 22e64eb test failed at the independent actor-visible-pixel check. Read-only calibration verified all 15 original signed GLB SHA256s (base plus 14 static instances; identity placements). The original eye (-1.5, 6, 13) is behind the opaque north shop row. All 270 approximate actor rays across sampled start/end positions intersect that row; all 81 sampled Door rays are blocked. These are triangle/approximate body-sample calculations, not measured raster visibility or a proven complete failure localization.

The new fixed inspection eye (0, 11.5, -1.7), target (-1.5, 1, 0), same 768×432 and 55° FOV, shows no opaque or blend intersections across those 270 actor rays; with approximate Door boxes the primary has 30–45 clear sample rays, peers 45/45, Doors 27/27. End positions use previously measured movement bound, not exact current runtime poses. All geometry, character positions, materials, physical states, independent raster union/equality and per-actor minimum 16 visible pixels remain unchanged. The original blocked camera is now an explicit negative, and the new per-ID/tick diagnostics expose visible counts, overlap, and pixel mismatches. Actual Vulkan rerun required; no engine or product admission change.

Independent source audit passed. Calibration script/receipt exact SHA256s recorded below; the original actual failure and independently verified 13-file archive remain unchanged.

- calibration script `ac168ccec3b2b2a9683a6643ad6843620466e27df3f238fd6b341e8035b9b64f`
- calibration receipt `949d8fcfa9ac63b40a3a61d23dc3e3cdcfcc66e09eff87c20c04c05726aa3bda`
- test source patch `17bd90c763bd449a291d41ae6236b1c8b2cd61d808ff2ba8812d43201f343d50`
