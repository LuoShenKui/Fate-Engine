#pragma once

struct NativeProject;
enum class NativeLookCapture { Still, Motion, Orbit, FaceLayers, Head360, NprStages };
int CaptureNativeLooks(const NativeProject& project,const char* output_directory,NativeLookCapture mode,const char* project_source_path=nullptr);

// Editor-only explicit unsigned static surface capture. argv is restricted
// to the documented content pin, role names, metric camera and fresh output.
int CaptureNativeStaticCharacterInspection(int argc,char** argv);
