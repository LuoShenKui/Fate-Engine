#pragma once

class NativeEditSession;
struct NativeSmokeEvidence;

// Launch the original runtime using an isolated copy of the current editor
// project. Neither the editor session nor its world save path is writable here.
int RunEditorPlay(const NativeEditSession& edit, bool headless_smoke = false, NativeSmokeEvidence* evidence = nullptr);
int VerifyEditorPlay(const char* path);
