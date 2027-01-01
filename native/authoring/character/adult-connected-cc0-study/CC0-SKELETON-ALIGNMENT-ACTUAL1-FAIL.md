# Actual CC0 anatomical alignment screen trial 1 — failed closed

Exact source `910fb70e972663e888c2eb650b0ab049e5b086db`, tree
`3a6764e40cf88987730a9dce488d9d8f36d50c94`. Cloud Linux Blender 4.3.2,
factory background/no-autoexec, one thread, bounded 90 seconds.
Script SHA `708e8b47d87d5724878ebc002ef2b9ba620911bc3f134c2166243c097cb22433`.

Pinned official CC0 library
`3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137`
and recovered exact neutral Base
`c7814e6fd877a920c9e9b08508896a6f0b5f4c84f6a847fe864c8960e6f0aa55`.
Both files independently rehashed unchanged after actual process.

**Actual EXIT2.** Raw log SHA
`3440e3aa649d9aa4ac66bef674035b9c2edf934c6a7fc57bab60ab5ff55760e9`.

Prior official library metadata selection (407 names, 135 anatomical
piece names, requested objects present, no armature datablocks) reached
and passed, but `append()` line57 fails
`ValueError: Exact selected object names after append`. This is
before linking the returned source objects to temporary scene or any
raw world geometry, Base correspondence, eye/UV or alignment metric.
Actual cause is not yet identified (returned names/missing objects
or append behavior); no conjectural correction. Source unchanged, no
scene save/export/render, no joint/weight/fit result, no private
body coordinates published.

Next proposed step: separate bounded read-only actual selective
append metadata diagnosis, request→returned names/count and any
parent ownership dependencies, no geometry or transform inference.
Do not weaken exact object identity/closure or rerun the geometry
trial until observed cause independently reviewed.
