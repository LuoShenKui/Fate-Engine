#pragma once

struct NativeProject;
enum class NativeLookCapture { Still, Motion, Orbit, FaceLayers, Head360 };
int CaptureNativeLooks(const NativeProject& project,const char* output_directory,NativeLookCapture mode);
