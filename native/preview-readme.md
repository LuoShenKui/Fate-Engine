# Fate Native Room Preview

Open **Fate Native Room.app**. The application starts the bundled Fate project and its Rust World Kernel. The preview uses Metal and runs independently of Unity.

- **WASD** move relative to the camera, **Space** jump, **E** interact
- Hold the right mouse button and drag to orbit, or press **C** for the overhead view.
- **L** toggle the door lock for development
- **F5** save, **F9** restore
- **N** toggle Anime Ramp, **O** toggle NPR outlines

From the bundle's Contents/MacOS directory, run `./fate_native_room --check-bundle` for the headless project and kernel check or `./fate_native_room --smoke-bundle` for the graphics, physics, navigation, audio and animation smoke test.

This is a local, ad-hoc signed technical preview. The package manifest records the build architecture and minimum system version. Engine source used for the preview is in **Contents/Resources/Source** under MPL-2.0. Third-party notices are in **Contents/Resources/Licenses**. See the included native README for the pinned dependency revisions and build entry points.

For a portable `bin/`, `project/`, `bundle.json` package, append
`--receipt NEW_FILE.json` to `--check-bundle` or `--smoke-bundle-headless`.
The destination's parent must already exist; existing files and symlinks
are refused. Exit status remains nonzero on a failed check or a write error.
A readable format-1 JSON receipt separates file integrity, project closure,
World Kernel, and offscreen graphics and records the manifest SHA-256,
resolved Recipe/asset, actual initialized backend and submitted frames when
available. `not_run` is not a pass. Use the process output for runtime detail;
a missing or incomplete JSON file is not evidence. These receipts neither
authenticate a publisher nor validate the build, a desktop swapchain, hardware
acceleration, or final art quality.

In the native scene editor, select an additional anonymous door instance and
choose **Remove door** (Control+Delete, or Command+Delete on macOS). The
primary room door and explicitly identified instances are protected. Undo
restores the same instance and its authored Recipe fields; Redo removes it
again. Save commits the updated Recipe only, without deleting any Brick or
asset files. Older world saves for a different door layout must not be used
as saves for the new layout.
