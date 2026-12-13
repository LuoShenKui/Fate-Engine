// SPDX-License-Identifier: MPL-2.0
#ifndef FATE_ART_LIGHTING_INCLUDED
#define FATE_ART_LIGHTING_INCLUDED

// All weights are authored in the artistic track. No BRDF, physical intensity or shadow map.
float FateArtSmooth(float value, float width)
{
    if (width <= 0.0f) return value >= 0.0f ? 1.0f : 0.0f;
    float t = saturate((value + width) / (2.0f * width));
    return t*t*(3.0f-2.0f*t);
}
// Use a half-Lambert coordinate so thresholds share the ramp's [0,1] domain.
float FateArtFillWeight(float ndl, float edge, float softness, float strength, float response)
{
    return FateArtSmooth(saturate(ndl*0.5f+0.5f)-edge,softness)*strength*saturate(response);
}
// Rim is an authored view edge gated by a separate directional light. Backfaces are excluded.
float FateArtRimWeight(float ndv,float ndl,float edge,float softness,float strength,float response)
{
    if (ndv <= 0.0f) return 0.0f;
    float silhouette = FateArtSmooth(1.0f-saturate(ndv)-edge,softness);
    return silhouette*saturate(ndl)*strength*saturate(response);
}
// Color multiplication is independent of geometry classification. Zero response is an identity.
float FateArtTint(float surface,float keyColor,float keyStrength,float keyResponse,
                  float environmentColor,float environmentWeight,float environmentResponse)
{
    float k = 1.0f+(keyColor*keyStrength-1.0f)*saturate(keyResponse);
    float e = 1.0f+(environmentColor-1.0f)*saturate(environmentWeight*environmentResponse);
    return surface*k*e;
}
#endif
