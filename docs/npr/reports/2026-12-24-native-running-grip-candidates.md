# N85 — Authored running grip rhythm candidates

The main Shino running motion still appeared rigid after the upper-arm
curve improvement. The signed source has constant authored grip keys on
24 non-thumb finger tracks. Rather than modifying the engine's cloth,
movement, animation timing or mesh, two reversible motion asset variants
use the actual rest finger geometry to derive flex axes in parent space,
and the original wrist-to-chest forward swing as their rhythmic input.
The original grip is retained; maximum added flex is 4 or 8 degrees
before the per-joint/finger weighting. Thumb and every other original
animation track are unchanged. Float32 key time order and the exact
loop orientation closure were verified. Maximum first/last segment
angular velocity discontinuities were 10.92 and 21.84 degrees/s;
maximum angular speeds were 36.27 and 72.54 degrees/s.

## Actual native A/B

The N81 official Release binary, source project and signed baseline were
used unchanged. Three runs of 168 native frames each and 12 true
1280x720 RGBA capture samples each passed. The rerun baseline was exactly
the accepted N81 candidate. The physical camera, NPC routes/support,
player locomotion/foot support, garment simulation, expressions and pose
publication records were unchanged. The actual hand/garment surface
audit reported 168 frames, zero residual contact and clear status in
each. All changed skeletal matrices belonged to the 24 selected
finger joints or their own descendants (32 total); no arm, hair, body
or other original bone changed. Maximum positional changes were
9.825 and 19.716 mm, respectively. All sample hashes matched the raw
captures. The original and candidate signed descriptors remain separate.

Actual paired full shots and enlarged affected regions were inspected.
The two changes are small; they are not a convincing improvement to the
overall running gesture. Neither candidate is selected as the default,
and the engine/project is not altered to claim visual success. Preserve
the technical evidence for later authored hand posing; concentrate on
higher-impact motion and composition rather than stacking invisible
micro-adjustments.

4-degree clip SHA-256:
`a3f8512319e850312488542a77311447f0616dab7a3919361e8ef3cae857fcc8`.

8-degree clip SHA-256:
`d6037caa66546d2520d01609a2a8b950e6c940f3b02f2e2a9910cc8c66dc2716`.

Archive containing exact candidate clips, author/verification scripts,
full native logs, captures, contact sheets and receipt SHA-256:
`f0449bc074a6c7d65f2883b8f7af3db16ead10e3a0c57bc95dd4a73071bd66b4`.

Technical A/B only. No final art, physical GPU or production acceptance.
