# V08-N12 native locomotion state-dependent presentation cadence

The previous fixed pose rate stays the default. An explicitly authored
`presentation_pose_hz_by_state` map chooses pose cadence for Idle,
Moving, Airborne and Sprinting. The motion mixer and presentation
selection share the same native Jolt measured speed, grounded and
sprint-state logic, including Move hysteresis. A different rate starts
a fresh local exposure period and publishes the new pose immediately;
a state change with the same rate preserves its cadence. At >60 display
Hz, secondary fixed-step prediction prevents rephasing before the
matching skeleton/spring pose has actually advanced. World simulation,
input, camera and root motion remain separate. Actor hitstop holds the
clock, and no dropped-frame catch-up pose queue is introduced.

Pure CPU at 60/120 display Hz: exact 12/30/24/12/continuous/30 rates,
immediate transition, invalid/dropped/paused cases, and read-only
prediction equal to actual secondary tick callback. The native
transactional author test saves only the new signed map, cold opens,
clears, rejects invalid values, stale Project, failed renderer
preflight and conflict with a continuous base. Existing exposure and
locomotion tests remain unchanged. Initial direct proof revealed that
doorless smoke uses preview mode rather than the older door smoke
flag; new explicit rate/state telemetry was not emitted. Actual old
state/publication counters nevertheless gave the expected 103 and all
physical gates; the telemetry guard was corrected, then the actual
scene was rerun to verify both explicit predicted and actual state.

Selected candidate: idle 12 Hz, ordinary movement 30 Hz, airborne
24 Hz, sprint 30 Hz. Actual 360-frame native idle/run/stop/jump sequence
transitions at frames 0:24,5:12,120:30,180:12,240:24,294:12.
Expected and actual publication count 103 (old fixed30 was 180);
ordinary 168 and sprint 168 both transition at 0:24,5:12,12:30,144:12,
expected and actual 75 each (old fixed30 was 84). The actual predicted
state equals the motion state's recorded state, and the publication of
every frame matches the local clock. All camera/world/grounding/roots
match the fixed30 baseline. Jolt 720/336/336 ticks and existing combined
body, hands and garment mesh gates all pass, body/hand zero, no
artificial hem; original cage/mesh strain .421552/.456450,
.431516/.457690, .447929/.469761. Each actual 12 raw SHA verified.
This gives a real authored state-dependent presentation mechanism; it
does not establish that the running loop or the animation as a whole
has reached the desired artistic standard.

Actual native GUI shows the four authored rates, saved only the new map,
cold restarted to the same values, Play/Stop then cleared and restored
all 120 original Project/dependency files byte-identically.
Saved enabled descriptor SHA256
f678c963be3d14a747cefa0b774eb9084a97efe214a80667607177df6f2771d7.
Actual independent package, full native Release regression and motion
video results are recorded separately when complete.

Final evidence: source b981abb, official Linux Release XML 152/152
tests, no failure, disabled or skipped, 556.39 seconds (76 graphics,
6 review). The native GUI-saved 49-file independent package was
relocated, original source hidden, and all three routes reproduced:
360 airborne/idle/run/stop, 168 ordinary, 168 sprint. Each has all
dynamic traces exact, 12 original image hashes exact, strict hand/body
zero. All 36 sampled real image hashes independently verified.

Actual side-by-side video is 8.4 seconds, 168 original images from
each of fixed30 and state-specific cadence, all 336 raw image hashes
verified with the same camera and world trajectory. It preserves the
difference in pose exposures; it is not an artistic sign-off or a
physical display frame-rate claim. Running remains at 30 Hz. Rear leg
gesture and actual natural animation continue independently.
