# Fate Native Room Preview

Open **Fate Native Room.app**. The application starts the bundled Fate project and its Rust World Kernel. The preview uses Metal and runs independently of Unity.

- **WASD** move relative to the camera, **Space** jump, **E** interact
- Hold the right mouse button and drag to orbit, or press **C** for the overhead view.
- **L** toggle the door lock for development
- **F5** save, **F9** restore
- **N** toggle Anime Ramp, **O** toggle NPR outlines

From the bundle's Contents/MacOS directory, run `./fate_native_room --check-bundle` for the headless project and kernel check or `./fate_native_room --smoke-bundle` for the graphics, physics, navigation, audio and animation smoke test.

This is a local, ad-hoc signed technical preview. The package manifest records the build architecture and minimum system version. Engine source used for the preview is in **Contents/Resources/Source** under MPL-2.0. Third-party notices are in **Contents/Resources/Licenses**. See the included native README for the pinned dependency revisions and build entry points.
