# Connected skin same-rig rest/bind review (unsigned)
The existing connected-skin split preflight is the authoritative geometric
source/corner/seam check. It deliberately does not verify a skeleton's
rest transforms. A newly authored head/neck/body may have entirely different
topology, but matching bone names alone is not a rest-bind contract.
This companion verifies the separate rest/bind prerequisite without
altering the original preflight, native loader, or Cook.

Use the accepted, explicitly reviewed original template GLB, the exact new
connected artist .blend (saved neutral), its previously captured and reviewed
actual connected-source witness, and actual semantic split GLB plus the
existing successful split receipt (including the source-witness digest).
Pin every input independently. The supplied template SHA is a deliberate
owner review choice, **not** this script's certification of ownership,
license, or prior art/asset approval. Never select rejected reference art.

In a fresh trusted local Blender 4.3 background process (no autoexecute,
exact invocation, no opened workfile), run:

```sh
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 \
  --python verify_connected_skin_rest_bind.py -- \
  --blend NEW_SOURCE.blend --blend-sha256 REVIEWED_SOURCE_SHA \
  --witness CONNECTED_SOURCE.json --witness-sha256 REVIEWED_WITNESS_SHA \
  --template APPROVED_TEMPLATE.glb --template-sha256 REVIEWED_TEMPLATE_SHA \
  --candidate SPLIT.glb --candidate-sha256 REVIEWED_CANDIDATE_SHA \
  --split-receipt SPLIT_REVIEW.json --split-receipt-sha256 REVIEWED_SPLIT_SHA
```

The tool independently reruns existing split validation and checks the exact
receipt. It opens only the pinned source in its own background process with
scripts disabled. It reads actual source bones, direct parents, unposed rigid
deform hierarchy and ordinary vertex LBS armature binding (no envelopes, DQ, masks, extra modifiers or nonbone groups), in the established native
X,Z,-Y world basis (bone-local axes retained). It independently decodes the
two GLB node graphs, named direct parent links and common ordered joint
palette, actual local/world matrices and actual dense inverse-bind accessors.
Each GLB joint's world × inverse bind must match identity. Every template and candidate skinned
mesh frame must be identity in the scene or immediately under the one
identity rig root; all must use exactly skin 0, a valid unique mesh owner; exact role mesh ownership and the existing triangle/
seam/morph/UV gate also apply. Compare template and candidate independently
against actual source, and directly against each other, at the already
established generic rig companion component tolerance 2e-5. The output is
stdout only with measured maxima, source/template/candidate/split receipt
hashes; all input hashes are checked again before reporting success.
No output file, source editing, save, retargeting, automatic role split,
normal repair, identity-catalog migration, or signing.

The comparison is a **numeric authoring preflight**, not exact native
`CompatibleSkeleton` acceptance. Exact native rig/float equality, selected
original asset ownership, compatible reviewed identity/expression bindings,
new painted UV resources, rederived physical contact metadata and real
runtime/graphics/Cook/closure remain independent gates. This does not review
other role geometry or endorse unrelated GLB resources. Trusted quiescent
local inputs only; no hostile filesystem-race guarantees.

## Source-only regression (actual Blender execution pending)
Run separately in a fresh background process:

```sh
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 \
  --python test_connected_skin_rest_bind.py
```

The synthetic regression uses genuine Blender-created neutral deform bones,
actual generated GLB streams from the existing split fixture, a changed
triangle and exported vertex-row count, and independently compares both
GLB skeletal matrices. It challenges changed actual local rest, direct
parent, inverse bind, palette order, role transforms, duplicate joint and
parent ownership, invalid skin, transformed/malformed template owner, non-LBS source options/nonbone group, stale split receipt and posed Blender bone.
It does not claim geometry from the existing fixture is artist-approved,
or that a genuine Blender-exported connected skin has already passed this
new companion. That separate cold-source actual integration must follow
after release of the existing CPU/test slot.
