# Native ordinary locomotion transition blend

Scope: original native Fate motion sampler, signed Project, industrial
editor, and real CC0 Shino selected narrow-hair asset. No new engine
or scene. This is a technical candidate, not artist/hardware approval.

## Measured problem
Actual 168-frame orbit-wide, same root/input and 30 Hz Move exposures.
The original uniform .15s coefficient reaches displayed Move weight .95
26 logical frames after start. The character is still at .084 after
23 elapsed frames from stopping. A global .08 reaches .95 in 12 frames
and .05 in 15 frames after stop; .10 and .12 take 16/20 and 20/20.
All three global candidates preserve route, camera and strict cloth,
but the global coefficient would also affect Air/Sprint.

## New original engine capability
Two optional independent overrides only for Idle→Move or Move→Idle,
persisting for that state fade; any interrupt reselects the original
default as appropriate. Omission remains legacy. Strict valid numeric
range .025–2, author save/rollback, preserved decimals and old assets.
Full official build and focused CPU/author tests 2/2 passed (23.41s).
CPU explicitly checks interruption and exact default replay.

## Do not trade shoe quality for faster blend
Original shoe 31 matched support samples: P50/P95/max 2.065/11.015/
13.729 mm. New .08/.08 with .12 sole budget yields P95 12.396 on the
same 31 samples and an extra right support pair at frame 26, peak
25.714 mm; rejected. At frame 24 the accelerated blend newly reaches
.95 while the gait is already late in right support; frame 26 is
inside the release fade, so simply reducing fully planted budget
does not fix that extra sample. .09/.06 budgets still produce that
25.714 mm peak and worsen common-sample tails (13.933/18.085 mm).
These are negative results, not accepted speed improvements.

Stop-only .08: first actual ordinary 168 frames preserved all 31
support samples and exact P50/P95/max, .05 reached at frame159 (15
frames after stop144), residual .00740 on last frame167 (old .08429).
Jolt/cadence 336 steps/75 publications, pin 1.86e-9m, mesh strain
.457685, cage .431516, minimum leg clearance -.014504m, no residual
body/hand pairs or old artificial hem. Twelve true 1280x720 SHA verified.
This is only the ordinary route so far, pending actual Air/Sprint,
native window authoring, full regression and relocated package.

Actual stop-only Air360 and Sprint168 subsequently passed same camera,
root, cadence and all strict robe/body/hand conditions. Nine matched
Air support samples exact; 24 Sprint support samples exact. Air .05
at frame195 (15 after stop180; old 25), Sprint .05 at159 (15 after
actual stop144; original never reached within168). The Sprint event
at40 is not a stop: verifier explicitly reads true Idle state, not
the Gait boolean. All Sprint pre-stop rows through143 for camera,
Gait, Sole, Support, SupportSolve, Jolt cloth, garment/hand/hem,
22,032 actual secondary matrices, rear swing, adaptive state and
face/expression are byte-identical across baseline and selected.
Air and Sprint mesh strain peaks .456416/.469763, hand/body0, 12
true SHA per mode. No claim that the pre-existing 60.117mm extreme
Sprint support transition has been fixed; it is unchanged.

Official default omitted: original 168 native route preserved all dynamic
traces and 12 true image SHA exactly. Official final CTest 152/152,
zero failures/skips, 76 graphics + 6 review, 500.29s. Native SDL/X11
authoring: stop alone enabled and .080, save changed only the descriptor;
cold re-open shows .080 and start disabled. Play initializes real Jolt
garment and Esc returns to editor; clearing stop restores all 54
original file SHA exactly. Saved GUI descriptor is the selected
packaging input. The 49-file relocation verification is running.

Final actual author-selected relocated package verified all 49 required
file hashes from the genuine editor-saved descriptor. Source project
directory was unavailable during playback. Air360, walk168, sprint168:
all dynamic traces and 36 true sampled image hashes exactly match
the direct selected stop-only candidate; strict body/hand clear.
After playback the source directory and its 54 original file hashes
were restored exactly. This is product workflow evidence, not
physical GPU or final artistic acceptance.
