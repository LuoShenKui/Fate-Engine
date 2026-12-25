SAMPLER2D(s_sceneShadowDepth, 1);
SAMPLER2D(s_actorShadowDepth, 2);
SAMPLER2D(s_peerShadowDepth, 3);
uniform vec4 u_peerShadowMap;
uniform vec4 u_actorShadowMap; // reciprocal local size, enabled, depth bias, reserved
uniform vec4 u_sceneShadowParams; // strength, depth bias, homogeneous depth, bottom-left origin
uniform vec4 u_sceneShadowTint;   // shaded linear RGB multiplier, softness in texels
uniform vec4 u_sceneShadowMap;    // reciprocal size, reserved

vec3 FateShadowProjection(vec4 lightClip)
{
    vec3 ndc = lightClip.xyz / lightClip.w;
    vec2 uv = ndc.xy * 0.5 + 0.5;
    if (u_sceneShadowParams.w < 0.5) uv.y = 1.0 - uv.y;
    return vec3(uv, mix(ndc.z, ndc.z * 0.5 + 0.5, u_sceneShadowParams.z));
}

// Solve the local receiver plane in the SAME UV / depth convention as
// the sampled map. A PCF tap must compare against the receiver's depth at
// that texel, not the depth at the original shading point. The latter
// falsely occludes planar surfaces when the directional key is grazing.
vec2 FateShadowReceiverGradient(vec3 projected)
{
    vec3 dx = dFdx(projected);
    vec3 dy = dFdy(projected);
    float det = dx.x * dy.y - dy.x * dx.y;
    float scale = max(dot(dx.xy,dx.xy),dot(dy.xy,dy.xy));
    if (abs(det) <= max(1.0e-16, scale * 1.0e-5))
        return vec2(0.0,0.0);
    return vec2(dx.z * dy.y - dy.z * dx.y,
                dx.x * dy.z - dy.x * dx.z) / det;
}

float FateShadowReceiverDepth(vec3 projected, vec2 gradient, vec2 lookup, float invSize, float bias)
{
    // The maps use point filtering: even a zero-radius tap rounds to the
    // containing texel. Account for that phase explicitly (both origins).
    vec2 texelCenter = (floor(lookup / invSize) + 0.5) * invSize;
    float delta = dot(gradient, texelCenter - projected.xy);
    // Degenerate almost edge-on receivers must not extrapolate an
    // unbounded depth across the map's finite light-space volume.
    return projected.z + clamp(delta, -0.25, 0.25) - bias;
}

float FateActorShadowCoverage(vec3 projected, vec2 gradient, float ndl)
{
    if (u_actorShadowMap.y < 0.5) return 0.0;
    vec2 uv = projected.xy;
    float depth = projected.z;
    if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0 || depth <= 0.0 || depth >= 1.0)
        return 0.0;
    float bias = u_actorShadowMap.z * (1.0 + (1.0 - ndl));
    float stepUv = u_actorShadowMap.x * u_sceneShadowTint.w;
    float blocked = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            vec2 lookup = uv + vec2(float(x), float(y)) * stepUv;
            if (lookup.x > 0.0 && lookup.y > 0.0 && lookup.x < 1.0 && lookup.y < 1.0)
                blocked += step(texture2D(s_actorShadowDepth, lookup).r,
                    FateShadowReceiverDepth(projected, gradient, lookup, u_actorShadowMap.x, bias));
        }
    return blocked;
}

float FatePeerShadowCoverage(vec3 projected, vec2 gradient, float ndl)
{
    if (u_peerShadowMap.y < 0.5) return 0.0;
    vec2 uv = projected.xy;
    float depth = projected.z;
    if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0 || depth <= 0.0 || depth >= 1.0)
        return 0.0;
    float bias = u_peerShadowMap.z * (1.0 + (1.0 - ndl));
    float stepUv = u_peerShadowMap.x * u_sceneShadowTint.w;
    float blocked = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            vec2 lookup = uv + vec2(float(x), float(y)) * stepUv;
            if (lookup.x > 0.0 && lookup.y > 0.0 && lookup.x < 1.0 && lookup.y < 1.0)
                blocked += step(texture2D(s_peerShadowDepth, lookup).r,
                    FateShadowReceiverDepth(projected, gradient, lookup, u_peerShadowMap.x, bias));
        }
    return blocked;
}

vec3 FateSceneShadow(vec4 lightClip, vec4 actorClip, vec4 peerClip, vec3 normal)
{
    vec3 projected = FateShadowProjection(lightClip);
    // Derivatives are evaluated before any per-pixel divergent control flow.
    vec2 gradient = FateShadowReceiverGradient(projected);
    // The disabled actor matrix is unspecified. Select a valid projected
    // point so derivatives stay finite even for static-only styles.
    vec3 actorProjected = projected;
    if (u_actorShadowMap.y > 0.5)
        actorProjected = FateShadowProjection(actorClip);
    vec2 actorGradient = FateShadowReceiverGradient(actorProjected);
    vec3 peerProjected = projected;
    if (u_peerShadowMap.y > 0.5)
        peerProjected = FateShadowProjection(peerClip);
    vec2 peerGradient = FateShadowReceiverGradient(peerProjected);
    vec2 uv = projected.xy;
    float depth = projected.z;
    bool inScene = uv.x > 0.0 && uv.y > 0.0 && uv.x < 1.0 && uv.y < 1.0 &&
        depth > 0.0 && depth < 1.0;
    float ndl = saturate(dot(normalize(normal), u_rampLight.xyz));
    float bias = u_sceneShadowParams.y * (1.0 + (1.0 - ndl));
    float stepUv = u_sceneShadowMap.x * u_sceneShadowTint.w;
    float blocked = 0.0;
    if (inScene)
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
            {
                vec2 lookup = uv + vec2(float(x), float(y)) * stepUv;
                if (lookup.x > 0.0 && lookup.y > 0.0 && lookup.x < 1.0 && lookup.y < 1.0)
                    blocked += step(texture2D(s_sceneShadowDepth, lookup).r,
                        FateShadowReceiverDepth(projected, gradient, lookup, u_sceneShadowMap.x, bias));
            }
    // Union rather than multiply: actor standing in an existing building
    // shadow must not receive a second, unnaturally muddy tint.
    blocked = max(blocked, FateActorShadowCoverage(actorProjected, actorGradient, ndl));
    blocked = max(blocked, FatePeerShadowCoverage(peerProjected, peerGradient, ndl));
    float amount = u_sceneShadowParams.x * blocked / 9.0;
    return mix(vec3(1.0, 1.0, 1.0), u_sceneShadowTint.rgb, amount);
}
