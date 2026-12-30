# Recoverable source/asset checkpoints

The cloud workspace is temporary. A local commit, a screenshot, and a test count
are not a backup. Do not claim a candidate survived until an independently
retrieved checkpoint reproduces the exact committed Git tree on a fresh clone.

The standard-library tool `tools/fate_source_checkpoint.py` packages a binary
Git diff and a JSON receipt against a **pinned, independently recoverable
baseline commit**. Ordinary Git-tracked binary assets (including Blender
sources), regular files, file modes, additions and deletions are included. The
receipt records the candidate commit/tree, exact patch byte count and SHA-256.
The full tree, not a sample of files, is reconstructed in a temporary index.

## Create and recover

1. Commit the intended candidate in a development branch. Check that large
   assets really are tracked. The tool rejects dirty tracked files and
   nonignored untracked files; ignored build output, external dependency data,
   Git LFS objects (as opposed to their pointers) and submodule contents are
   **not** stored by this tool. Preserve such files separately if required.
2. From the repository root, create the archive outside that checkout:

       python3 tools/fate_source_checkpoint.py create --base <known-base-commit> /tmp/fate-candidate.zip

   The tool checks that the base is an ancestor and verifies the archive after
   writing. It never pushes or merges branches. It refuses an existing output
   file.
3. Save the archive and the tool itself to an authorized durable destination.
   Record their exact retrieval location and archive SHA-256. A temporary
   pathname alone is not a successful backup. The supplied receipt is an
   integrity check, not a signature or authentication of authorship.
4. Retrieve the archived bytes independently. In a fresh checkout that has
   only the pinned base, use the saved tool to verify and restore:

       python3 /path/to/fate_source_checkpoint.py --repo /tmp/fate-fresh verify /path/to/fate-candidate.zip
       python3 /path/to/fate_source_checkpoint.py --repo /tmp/fate-fresh restore /path/to/fate-candidate.zip

   Verification uses a temporary Git index (it may populate local Git object
   storage, but does not change the working tree or actual index). Restore
   requires a clean worktree exactly at the pinned base and stages the changes;
   it does not change branch refs or recreate the original commit metadata.
   The restored index tree must equal the recorded candidate tree.
5. Only after verification, label the committed source/artifact **recoverable**.
   Record actual compile, feature, native capture, and artist acceptance
   independently with their own evidence. This receipt deliberately sets
   compile/function/visual to `not_evaluated`. Recovered does not mean usable
   or visually accepted. See [NPR Acceptance](../npr/Acceptance.md).

Run focused regression (no C++ toolchain or Blender required):

    PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s tools/tests -p 'test_fate_source_checkpoint.py' -v

The positive fixture uses a fresh clone created before the candidate commit
exists, with source edit, binary asset, file mode and deletion. Negative
fixtures cover corrupted patch, altered tree receipt, uncommitted source,
wrong-base or dirty restore, and existing checkpoint refusal.
