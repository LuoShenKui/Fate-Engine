# Fork Saved Project Revision — bound assets only (CPU API)

`NativeEditSession::ForkSavedProjectRevision` produces an independent editable
saved **v1 bound revision**, not an installer, shipping export, source file
repository, or whole-directory backup. It is intentionally a CPU authoring
API first; no GUI or runtime admission is changed. Choose a new absolute
sibling directory from a clean opened project with a complete actual local
dependency seal. Ordinary Save may invalidate that seal, so reopen before
forking. Unsaved Recipe or Fidelity default changes must not be inferred
from previews; the persisted source is authoritative. The original session
and its history remain independent.

The existing native edit loader re-observes the original opened exact file
closure. Every actual consumed dependency is copied to a fresh private
sibling staging directory, using the same relative path and checked actual
hash and byte count. No unbound library files are enumerated or copied. The
API refuses editor-only catalog/template descriptor fields because the
normal runtime loader does not consume their complete dependency graph.
It rejects nonlocal or symlink dependencies, stale source, nested/occupied
destinations, occupied staging, and unsupported atomic no-replace
publication. The bounded closure has a 4096-file/512 MiB aggregate cap
and 128 MiB per-file cap.

A real independent native editor cold-open in staging must reproduce the
entire original dependency seal (including the descriptor and Recipe).
The original closure is checked again before exclusive no-replace
publication, then the final folder is independently cold-opened and checked
before returning the new session. If the final cold-open fails after publication,
the already-visible destination is retained and an explicit partial-outcome error
is returned; no usable editable session is reported. Staging cleanup never
removes a published folder, even if a cooperating user has added files.
No original file is written and there
is no automatic signing. This is a trusted, quiescent local filesystem
workflow with cooperating owner staging and no-replace publication;
not a guarantee against hostile concurrent filesystem mutation or power loss.

The separate `fate_native_saved_project_fork` CPU CTest creates a real
repository-owned navigation scene, actual skinned character GLB, local Door
Brick manifest, all three signed Fidelity presets and a placed static prop.
It forks, verifies exact consumed contents (omits unbound note), edits
Door, static instance and wind only in the fork, performs native Save and
cold reopen, compares entire original byte inventory, and exercises dirty
and stale valid manifest, occupied/nested destination/staging, editor-only
catalog, nonlocal and symlink dependency refusal. Symlink-specific fixture
requires host support. No native display, art or external model is needed.
Source-only until actual compile and execution.

The source review verifies the post-publication failure ownership transition
without injecting a filesystem race: the staging-only handle releases its
ownership via a no-throw boolean immediately after atomic publication, before
any final reopen or allocation, and its path is never reassigned to the final
directory. The partial-outcome branch is source-reviewed, not an executed
concurrent-writer fault injection.
