# Fate NPR: comparison with Guilty Gear and next engineering gates

2026-12-24. The comparison is the product-quality direction, not a claim
that Fate's current technical checks are equivalent to the shipped art.
Primary references: Arc System Works technical artist Junya C. Motomura,
[GDC 2015 Xrd art presentation](https://media.gdcvault.com/gdc2015/presentations/Motomura_Junya_GuiltyGearXrd.pdf);
[Strive developer interview](https://www.unrealengine.com/developer-interviews/how-guilty-gear--strive--hits-an-ultra-combo-with-groundbreaking-visuals-and-gameplay).
Xrd's authored topology, vertex-controlled shadow threshold and normal,
independent lighting, explicit line art, pose-by-pose deformation and
nonuniform scale target the selected shot's illustrated readability.
Strive extends art-directed shading and animation expression. Fate must
also preserve true freely rotating 360° cameras, binocular view,
real gameplay input, Jolt contact and independent scene/character light;
a fixed fighting-plane composition is not a sufficient acceptance test.

## P0: next work, in acceptance order

1. **Whole-body authored poses and deformation**. Existing Ozz locomotion,
   presentation exposure, foot support, face corrective morphs and spring
   cloth are a base. They are not pose-by-pose authored animation.
   Implement author-owned per-frame pose overrides, bounded nonuniform
   local scale/stretch and mesh-swap semantics independent of gameplay
   root. Explicitly separate physical simulation skeleton from display
   deformation; validate hand/body/garment contacts on actual final
   published mesh and both eyes. Start with one deliberately authored
   neutral/run/stop motion on the existing licensed character, then
   construct a production anime topology/rig target. Do not equate more
   bones or constant 12 Hz sampling with good animation.

2. **Artist-controlled cel shadows across the entire figure**. Signed
   custom material groups, face SDF, normal correction and independent
   light already exist. Add opt-in vertex shadow-threshold control with
   explicit data channel/neutral value and signed material ownership,
   preservation of original outline alpha and legacy shader behavior.
   Verify actual rendered clean boundaries from the same camera,
   intentional shade on the same region across angles, no change for
   unbound slots and other characters, and zero RGB under total darkness.
   Then add independent illuminated/shadow-color authoring and per-part
   key direction without changing physical lighting.

3. **Art-directed linework and surface geometry**. Existing outline
   weights and painted textures cannot substitute for internal line
   primitives that remain stable at close-up and 360° viewing. Prototype
   one real garment/hair seam with authored internal line representation,
   compare distance/angle temporal stability and occlusion. The character
   must have silhouettes, face, hair, clothing and hands intentionally
   shaped for the target style; no generic rig is final art.

4. **View-dependent deformation for freely rotating cameras**. Existing
   face targets are bounded and verified on two real rigs; extend the
   artist rigged templates and world-independent corrective layer toward
   entire body, ears, fingers and stylized extreme pose. Inspect front,
   side, rear, oblique, high and neutral low angles, both eye views.
   Reject inverted triangles, camera jitter and invalid physical contacts.
   No per-eye contradictory geometry.

## P1: composition and production

- Author precise pose timing, frame holds, smears, impact frames, trails
  and camera/lighting events with art-source data; present a meaningful
  real playable action rather than ticking independent effect checkboxes.
- Preserve 120 Hz real cloth but permit authored display folds/pose
  silhouettes with hard coverage/penetration checks. Existing own-body
  and peer-body audits are not proof of complete clothing-layer contact.
  Investigate the actual front waist dark patch without assuming it is
  a texture or mesh error; measure signed final skirt vs top geometry,
  distinguish authored waist overlap from new dynamic penetration.
- Continue the original native editor with pose/region/morph/normal
  authoring, reversible signed asset revisions, preview, cold loading,
  and independent packaging. Keep the same modest street and prioritize
  character art. Hardware FPS, physical devices and final artist review
  remain separate.

## Current baseline and scope

N90 artist-group UI and formal regression are still being completed.
N91 corrected earlier raw-linear display evidence; future human-facing
comparison must use display sRGB or an actual native window. N92
prepared real three-style wide + eye-level 360° review (same signed
original project, no new demo); it is a quick evaluation step, not the
main P0 development substitute. Subsequent workload should favor the
whole-body art pose and vertex shadow-control contracts above, rather
than repeating marginal finger/vertical parameter adjustments.
