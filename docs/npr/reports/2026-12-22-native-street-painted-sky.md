# Painted daytime background
The original street uses a portable GLB with an original CC0 360-degree sky
painting, pale horizon and differently shaped cloud banks. It is deliberately
not environment lighting: character mood, scene illumination, reflection and
world collision are unaffected. The paved ground and physical street ends are
unchanged.

A Recipe static instance can opt into `presentation_background: true` with
`collision_mode: visual_only`. Only one, entirely opaque background is allowed
in a scene. The color pass draws the background before normal foreground with
depth writes and ramp lighting disabled; the gradient must not inherit face-normal bands. Orthographic authoring ignores it for image, framing
and hit testing. Perspective picking and hard-depth effects also ignore it.
The editor hierarchy can find/remove/transform the layer; it cannot duplicate
it or enable its collision. Save and standalone staging use the same Recipe.

Generate a candidate from the verified street depth project with
`author_street_day_sky.py <existing-root> <new-root>`. Verify the same wide
sprint and eye-level walk with `verify_street_shop_rows.py --native-sky`.
Run `verify_street_sky_contract.py` against the candidate and keep F10,
orthographic viewport and standalone verification separate from art sign-off.
