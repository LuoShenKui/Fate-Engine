#pragma once

class NativeEditSession;
struct NativeSmokeEvidence;
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
struct NativeEditorPreviewStopControl;
#endif

// Launch the original runtime using an isolated copy of the current editor
// project. Neither the editor session nor its world save path is writable here.
int RunEditorPlay(const NativeEditSession& edit, bool headless_smoke = false, NativeSmokeEvidence* evidence = nullptr
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
    , NativeEditorPreviewStopControl* stop_check=nullptr
#endif
    );
int VerifyEditorPlay(const char* path);
