# Exact b70e880 integrated acceptance: 52/54, two real failures

Actual 38 selected native targets compiled/linked, 54 selected CTests
ran from 221 registered (167 unselected). 52 passed, two failed, 267.66 s,
exit 8. The two new tests fail in the actual native player after a signed
TriggerZone-to-Door action: the trace shows OnEnter/side_door/OnUsed and
OnLeave/side_door/OnDenied, then the existing open-door character probe
fails at feet Y=0.275624, Z=1.95 and door state/collision/GPU pose
synchronization fails. This establishes a real integration failure; exact
cause is under investigation. Do not label the UI or event feature complete
on this basis. No test was skipped or silently softened.

- `fate_native_vulkan_trigger_door_actions` failed.
- `fate_native_vulkan_trigger_door_action_ui` failed.

Both actual newly integrated V02/03 native endpoints/contact passed (1.34s
and .90s), as did all preceding 50 gates. Independently executed real
additional V03 direct endpoint check 9/9 original identity endpoints,
zero changed behavior; not counted among the 54. Rust locked offline 30
regular + 1 explicitly executed 30s soak test = 31 unique passed; this
does not establish actual native collider synchronization.

The private full runner receipt hash and raw build/CTest/Rust digests
are recorded in sanitized-receipt.json. Nineteen explicit fixture inputs
were digest rechecked without change. The current runner's direct Project
descriptor hashes do not alone attest all transitive asset dependencies;
the next runner will strengthen that with full Project-local closure
fingerprints. Public summary logs omit working-directory prefixes.
No private raw asset/render or artistic/hardware acceptance claimed.
