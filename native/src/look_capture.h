#pragma once

struct NativeProject;
enum class NativeLookCapture { Still, Motion, Orbit };
int CaptureNativeLooks(const NativeProject& project,const char* output_directory,NativeLookCapture mode);
