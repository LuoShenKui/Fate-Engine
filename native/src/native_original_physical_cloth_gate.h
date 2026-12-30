#pragma once
struct NativeProject;
// Existing 168-frame native Ozz/Jolt/held support/contact functional gate.
// No renderer or file publication. Unsupported original profiles fail closed.
int VerifyOriginalPhysicalClothProject(const NativeProject& project,bool keyed=false);
