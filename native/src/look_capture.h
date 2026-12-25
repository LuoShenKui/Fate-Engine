#pragma once

struct NativeProject;
enum class NativeLookCapture { Still, Motion, Orbit, FaceLayers };
int CaptureNativeLooks(const NativeProject& project,const char* output_directory,NativeLookCapture mode);
