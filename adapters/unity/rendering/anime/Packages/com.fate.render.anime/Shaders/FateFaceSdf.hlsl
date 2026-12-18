// SPDX-License-Identifier: MPL-2.0
#ifndef FATE_ANIME_FACE_SDF_INCLUDED
#define FATE_ANIME_FACE_SDF_INCLUDED

// Red = authored illumination threshold, green = protection weight.
// The two samples come from UV and mirrored UV. Positive right uses authored UV.
// Inputs f/r are projections of a normalized key direction onto the head axes.
// This is a threshold field (often called face SDF in anime pipelines), not a geometric distance field.
float FateFaceSmooth(float value, float width)
{
    if (width <= 0.0f) return value >= 0.0f ? 1.0f : 0.0f;
    float t = saturate((value + width) / (2.0f * width));
    return t * t * (3.0f - 2.0f * t);
}

float FateFaceCoordinate(float f, float r, float thresholdA, float thresholdB,
                         float protectA, float protectB, float fallback,
                         float softness, float seamWidth, float shadowCoord, float litCoord)
{
    // At vertical poles the horizontal direction is ill-conditioned; fade to surface lighting.
    float planar = sqrt(f*f + r*r);
    float safePlanar = max(planar, 0.00001f);
    float front = f / safePlanar;
    float side = r / safePlanar;
    float angle = saturate(0.5f + 0.5f * front);
    // A narrow crossfade near the front/back centerline prevents a mirrored-map pop.
    // Blend classified results, not thresholds, so authored shadow shapes remain independent.
    float a = FateFaceSmooth(angle - thresholdA, softness);
    float b = FateFaceSmooth(angle - thresholdB, softness);
    a = a + (1.0f-a)*saturate(protectA);
    b = b + (1.0f-b)*saturate(protectB);
    float selectA = FateFaceSmooth(side, seamWidth);
    float lit = b + (a-b)*selectA;
    float coord = shadowCoord + (litCoord-shadowCoord)*lit;
    float influence = saturate(planar / 0.15f);
    influence = influence*influence*(3.0f-2.0f*influence);
    return saturate(fallback + (coord-fallback)*influence);
}
#endif
