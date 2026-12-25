#pragma once

// Signed character garment physical material, independent of artistic
// rendering and solver quality. The legacy selected native settings are
// the exact defaults; omission preserves existing content.
struct JoltFabricMaterial
{
    float stretch_compliance=0.F;
    float shear_compliance=0.F;
    float bend_compliance=.001F;
    float friction=.18F;
    float damping=2.F;
    bool operator==(const JoltFabricMaterial&)const=default;
};
inline bool ValidJoltFabricMaterial(const JoltFabricMaterial& m)
{
    // Same bounded numerical domain as NativeJoltGarment::Initialize.
    // Comparisons reject NaN and infinities as well as out-of-range input.
    return m.stretch_compliance>=0.F&&m.stretch_compliance<=.001F&&
        m.shear_compliance>=0.F&&m.shear_compliance<=.001F&&
        m.bend_compliance>=0.F&&m.bend_compliance<=.01F&&
        m.friction>=0.F&&m.friction<=1.F&&m.damping>=0.F&&m.damping<=2.F;
}
