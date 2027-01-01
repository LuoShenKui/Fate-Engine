# Explicit abstract-only structural metadata restoration

The actual stock Blender 4.3.2 abstract export omitted one nondeforming
structural root and reparented its trunk. It failed the exact original
raw gate. This separate technical derivative utility does not change
that result, does not change the exporter or validator, and does not
admit arbitrary rigs or real human assets.

Pure synthetic tests:

    python -B test_abstract_structural_root.py
    python -B test_generic_multisurface_raw.py

Future separately approved exact actual invocation:

    python -B normalize_abstract_structural_root.py STOCK.glb STOCK_SHA INDEPENDENT_WITNESS.json WITNESS_SHA FRESH_PRIVATE_DIR

Trusted canonical input paths and independently supplied exact hashes
required. No overwrite or arbitrary source file discovery. The utility
permits only the original nine named abstract nodes, exact structural
root between rig and trunk, four declared deform branches and three
independent three-vertex, one-triangle surface owners. This is a
fixture-scoped prerequisite, not a generic retargeter. Exact existing
positive per-surface domains and shared deform-palette set required;
absent root cannot be in a palette or have a skin attachment or weight.

Algorithm:
1. Require exact pins and stock omission of only the measured root, with
   actual trunk directly under identical rig. Verify unchanged raw gate
   actually rejects original stock against original source witness for
   the known exact missing node inventory.
2. Independently construct diagnostic *projected witness* from original
   measured witness only: omit that one nondeform structural node and
   change its sole retained child parent to rig. Keep every other
   source field (including all world transforms, material, geometry,
   palette/weights) unchanged. Call existing strict raw validator on
   original stock bytes with this projected witness. Full closure,
   surviving rest/IBM, indexed position/normal/UV corners and named
   raw weight checks must pass; this is explicitly a **projected
   diagnostic**, never original strict source acceptance.
3. Use original independently measured root world plus actual stock
   rig/trunk worlds, compute new root local and compensating child
   local. Append only that structural node (no existing index change),
   replace the rig's child index and trunk's local transform. Reverse
   those changes in-memory and compare the entire original JSON value
   tree. All other JSON fields exactly unchanged; entire BIN chunk
   including padding byte-exact. Recompute every retained world from
   both actual graphs and require maximum absolute difference <=1e-9
   (tighter than existing source rest comparison); restored root world
   same tight bound to measured source. No geometry/weight/IBM rewrite.
4. Write explicit derived artifact and preflight receipt only into a
   fresh 0700 folder. Apply unchanged strict raw validator using original
   independent witness SHA, not projected diagnostic witness. If this
   strict comparison fails, retain actual derivative and failure receipt
   and stop. Verify original input bytes unchanged and derived digest
   before any strict success receipt. No signing or product admission.

The actual stock failure/bytes remain immutable. The tiny existing pure
synthetic fixture tests exercise a nonidentity measured structural
rotation and exact compensating trunk local, all unchanged JSON/BIN and
independent strict derived proof; wrong missing/parent/deform/root,
retained world, near-rigid restoration that would change retained world,
wrong input pin, malformed skin/owning geometry/weights, already
normalized input and forged derivative hash are refused. No Blender
or actual recorded stock artifact has been normalized in this source
patch. The existing raw suite must still pass unchanged.

If actual derivative passes, **separate** cold DCC step must reopen exact
saved generated Blender source, independently recapture exact original
witness against that file SHA, verify original stock failure and
normalized derivative strict receipt/pins; existing stock-only cold
mode remains unchanged. Then separate source-measured Blender neutral
and one authored abstract pose vs actual native imported indexed
skinning, not an assumption from raw metadata. This utility issues no
cold/native result or scene/play authorization.
