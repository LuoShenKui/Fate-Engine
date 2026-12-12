// SPDX-License-Identifier: MPL-2.0
#ifndef FATE_ANIME_CHARACTER_DETAIL_INCLUDED
#define FATE_ANIME_CHARACTER_DETAIL_INCLUDED

// Authored iris, lower-fill and catchlight masks are independent of scene lighting.
// Mask values are linear data, not display-space colors.
float FateEyeFloor(float ramp, float iris, float floorValue)
{
    return ramp + (max(ramp, floorValue)-ramp)*saturate(iris);
}
float FateEyeFill(float iris, float fillMask, float strength)
{
    return saturate(iris)*saturate(fillMask)*strength;
}
float FateEyeCatchlight(float glintMask, float strength)
{
    return saturate(glintMask)*saturate(strength);
}
// The flow map encodes a signed tangent-plane vector. Very short vectors fall
// back to the authored mesh tangent; this includes quantized neutral 0.5.
float FateHairFlowLengthSquared(float x,float y) { return x*x+y*y; }
float FateHairBand(float coordinate,float center,float width,float softness)
{
    float distance = abs(coordinate-center);
    if (softness <= 0.0f) return distance <= width ? 1.0f : 0.0f;
    float t = saturate((distance-width+softness)/(2.0f*softness));
    return 1.0f-t*t*(3.0f-2.0f*t);
}
// No highlight on unlit or back-facing surfaces; a smooth gate avoids a pop.
float FateHairGate(float ndotl,float ndotv)
{
    return saturate(ndotl*4.0f)*saturate(ndotv*4.0f);
}
float FateHairWeight(float coordinate,float center,float width,float softness,
                     float mask,float strength,float gate)
{
    return FateHairBand(coordinate,center,width,softness)*saturate(mask)*strength*saturate(gate);
}
#endif
