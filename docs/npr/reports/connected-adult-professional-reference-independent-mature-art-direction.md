# Independent professional anime reference comparison: mature art direction, not copying a model

Inspected the actual three original-clothed Shino head crops (front, quarter, profile) and compared the already rejected actual Bob05 layered views with the owner-provided mature anime three-view reference. Actual Shino crops are Blender CPU Cycles glTF unlit fallback, 4 samples, original alpha/textures, not Fate/MToon; Bob05 is Workbench TEXTURE. They are not illumination-matched, and no cross-image beauty/geometry threshold is inferred. All relevant existing image SHA-256 values were checked. Shino is a youthful anime reference for separable art roles only, not a target character/model to import or copy. No reference pixels, meshes or proprietary derivations included.

- Original authorized Shino source SHA-256: 1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5
- Actual reference crop receipt SHA-256: bab216ef876063c89c9fab4b64130deac6843daede896a325c7a8048466513fb
- Owner-provided guide: reviewed privately; image and source digest excluded from public report.
- Rejected Bob05 actual render receipt SHA-256: 0bd2dd29fce08904c5a5293585ca11acdc99f5934bb3e8bf8ea30d97525be2ce
- Actual Bob05 layered front SHA-256: e34d3d76fbbfa0dc5f674d8ef11b2e15c1a3fe7b46bfa353cfcd3df2b60b1f7a

## Clear approximate front landmark differences

Small manual readings on visible landmarks, using the rendered image pixel coordinates and normalizing by iris-center horizontal separation, not physical scale. No projection-matched reconstruction, automatic landmark fitting, or vertex copying. Hair occlusion, drawing perspective, lash contours, expression and approximated endpoint choices mean these are directional estimates only.

| Approximate ratio | Youthful Shino | Owner mature guide | Actual rejected Bob05 |
|---|---:|---:|---:|
| Eye center level to chin / iris separation | 1.10 | 1.33 | 1.68 |
| Eye center level to mouth line / iris separation | 0.72 | 0.80 | 1.04 |
| Clearly visible eye opening width / iris separation | about 0.5 | about 0.5 | about 0.48 |
| Clearly visible opening height / iris separation | about 0.34 | about 0.30 | about 0.21–0.23 |

Directional conclusion: the lower face length and eye aperture shape/coverage need deliberate stylized redesign. Simply widening both eye globes was already visually rejected, and horizontal eye aperture width relative to spacing is not the main discrepancy. The mature guide places the face proportion between the very youthful Shino and too-long realistic Bob05. Do not turn these approximate ratios into runtime slider acceptance or exact vertex targets.

## Concrete mature art decisions

| Region | Useful reference observations | Direction for original design |
|---|---|---|
| Eye shape / sclera | Shino has a very tall circular opening and clear white edge. User guide has angled almond shape, stronger crest and narrower outer taper. Bob05 has horizontally not-tiny but vertically shallow/inset opening and realistic exposed whites. | Sculpt distinct upper arc, outer canthus taper, lower arc and asymmetric subtle expression; keep coherent socket coverage, not inflated spheres. Iris should approach lower lid and be partly covered from above. |
| Iris / line roles | Shino high contrast multicolor iris, dark rim, separate glints and heavy upper lash makes readable illustrations; not the mature target style. User guide dark violet iris, more muted upper mass, lower lighter area, sparse highlights and clear thick upper lash with faint lower edge. Bob05 looks like unadorned realistic globes. | Original muted violet pigment planes and separately controllable mask/glint, visible brows and original lash line geometry/texture with occlusion depth. No opaque patches distinguished only by shading. Verify close front/quarter/profile and blink. |
| Nose/lips/chin | Shino tiny front nose mark and sharp side button nose, short chin; user guide restrained but recognizable nose bridge/small tip, slight philtrum and soft smile, gentle pointed adult chin. Bob05 remains protruding rounded adult lips/realistic nostrils and longer face. | Independently design face planes and silhouette from front+profile; shorten lower face distribution and soften protrusion, preserve nose bridge/tip and lip volume without nostril black spots or a featureless flat wedge. Keep actual subtle mouth corner lift and optional expression controls. |
| Cranium / cheeks | Shino large round skull with low youthful facial features. Owner has broader adult cheek-to-jaw flow and narrower oval/chin, visible high asymmetrical forehead framed by sweep; Bob05 has exposed tall forehead and heavy helmet. | Keep adult coherent head/neck, visually balance cranial volume and orbit/midface without copying youth ratio; soft cheek plane toward chin, not a long masculine or infant silhouette. Forehead must be judged with correct asymmetric fringe. |
| Hair mass / roots | Shino demonstrates hair roots into directional blade/locks and layers with different lengths, but blunt fringe and long straight locks are not owner target. User guide side-root part, broad asymmetrical forehead sweep, cheek framing and staggered tapered inward-curved bob near collar. Bob05 rounded helmet and narrow exterior strips. | Author joined broad primary masses with intentional rooted side part and connected strand flow, structured overlapping clumps with varied curved ends and stepped silhouette; only then sparse supporting locks. Check front/quarter/profile/rear silhouette and genuine contact/coverage, not a full shell plus raised strips. |

Technical role lesson: actual Shino source study distinguishes sclera, iris, highlight, lash, eyeline, brow, mouth and face skin materials. Separate original semantic roles can support independently controlled eye/lid/hair art in Fate without reusing Shino topology, textures, rig or character. The source is reference-only. User target and all production acceptance remain unmet.

## Actual reference image digests

- Shino front: bff3a6c55321d84c17df3c83bdf5ed0e7a1dbf9c1c50beec4d072d13917efb8a
- Shino quarter: 7aab263179725dfd51385069f594274d1a42136f214f0ce402e1eb40185ab6c2
- Shino profile: 4e6c93051153007d3d427c08f95cc6fe203a3da95d182f6fbc97a717817aa75a
