# N91 — Linear measurement vs display evidence

Native headless capture reads a linear RGBA8 viewport texture. The
runtime window's configured sRGB swapchain converts the linear scene
for presentation once; the explicit 2x resolve also operates in linear
light. Uploading an untagged linear PNG/JPEG directly as a display image
therefore materially understates brightness. This is a review/export
presentation issue, not a change to authored illumination.

The original N89 per-frame SHA, raw samples, strict exposure/cloth gates
and package comparison remain unchanged. Fourteen existing native
RGBA samples (original + graphic, seven states) were individually
verified against their original actual log digests, then converted
with the standard linear-to-sRGB transfer once for human review.
Alpha remains identical and total darkness remains RGB exactly zero.
The compared images are display derivatives of already quantized
RGBA8 samples, not claims of bit-identical physical window capture.
The original/corrected samples and all seven states were delivered
with an explanation of the earlier display error.

Reusable `native/tools/export_native_display_evidence.py` exports
display-ready PNGs with sRGB metadata plus a separate raw/display
SHA manifest, without modifying original measurement files. It rejects
incorrect dimensions, invalid or duplicate capture records, changed
bytes and display-encoded inputs. It checks all native raw-stream
digests even when only a subset of frames is exported; selected saved
linear PNGs are also accepted when their original raw byte SHA matches.
Output is staged and published only after verification. The standalone
CPU test covers transfer, unchanged alpha, total-darkness, incorrect
raw digest, double-encoded rejection, and no partial outputs. The same
tool independently exported five actual N89 saved source samples
(sunny, overcast, midnight, darkness, reset).

Formal graphics/runtime acceptance still uses the original linear
digital evidence; human art review should use the display-ready image
or actual native Play window. No PBR/NPR, lighting, model, material,
physics or camera values were changed by this export utility.
