// Optional signed unsigned-distance ink field, measured in source texels.
// The analytic 1D box-filtered coverage caps subpixel stroke opacity, and
// smoothly fades before the stored field's finite distance range saturates.
// Caller samples a linear data texture and multiplies the existing lit RGB;
// do not edit alpha, depth, other slots, or add emissive radiance.
float FateSurfaceInkCoverage(float encodedDistance, float footprintTexels,
                            float halfWidthTexels, float maxDistanceTexels)
{
    float footprint = max(1.0, footprintTexels);
    float distanceTexels = saturate(encodedDistance) * maxDistanceTexels;
    float limit = min(1.0, 2.0 * halfWidthTexels / footprint);
    float integral = clamp((halfWidthTexels + 0.5 * footprint - distanceTexels) / footprint,
                           0.0, limit);
    float minifyFade = saturate((maxDistanceTexels - footprint) / (0.5 * maxDistanceTexels));
    return integral * minifyFade;
}
