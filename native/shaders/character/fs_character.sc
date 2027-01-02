$input v_normal, v_uv, v_world, v_shadow_bias, v_face_ownership
#include <bgfx_shader.sh>
#include "FateRamp.hlsl"
#include "FateCharacterDetail.hlsl"
#include "FateFaceSdf.hlsl"
#include "FateSurfaceInk.hlsl"
SAMPLER2D(s_characterBase, 0);
SAMPLER2D(s_characterHair, 1);
SAMPLER2D(s_characterFace, 2);
SAMPLER2D(s_characterHardDepth, 3);
SAMPLER2D(s_characterInkDistance, 4);
uniform vec4 u_characterReveal;
uniform vec4 u_characterFaceField;
uniform vec4 u_characterFacePaint; // linear RGB multiplier, painted shadow strength
uniform vec4 u_characterFaceUvRect;
uniform vec4 u_characterFaceRight;
uniform vec4 u_characterFaceForward;
uniform vec4 u_characterHairBand;
uniform vec4 u_characterHairArt; // linear RGB tint, legacy view response
uniform vec4 u_characterView;
uniform vec4 u_geometryColor;
uniform vec4 u_characterOptions;
uniform vec4 u_characterImpact;
uniform vec4 u_characterInkParams; // width, max distance, strength, resolution
uniform vec4 u_characterInkTint;
uniform vec4 u_characterShadowBias;
uniform vec4 u_staticFaceOwnershipKey; // actual static-only normalized virtual key, w enables
uniform vec4 u_staticFaceOwnershipTint; // linear RGB, alpha untouched
uniform vec4 u_characterRampNormalGuide; // resolved world direction, ordinary diffuse-ramp blend
uniform vec4 u_rampColors[8];
uniform vec4 u_rampStops[7];
uniform vec4 u_rampLight;
uniform vec4 u_rampOptions;
void main()
{
    vec4 color = texture2D(s_characterBase, v_uv) * u_geometryColor;
    if (u_characterOptions.x >= 0.0 && color.a < u_characterOptions.x)
        discard;
    if (u_characterReveal.w > 0.0)
    {
        vec2 uv = gl_FragCoord.xy*u_characterReveal.xy;
        if (u_characterReveal.z > 0.5)
            uv.y = 1.0-uv.y;
        float nearestHard = texture2D(s_characterHardDepth,uv).r;
        // Test the line's own depth against the hard world and actor, in
        // addition to the main pass requiring nearer visible tagged hair.
        if (gl_FragCoord.z >= nearestHard)
            discard;
    }
    if (u_rampOptions.x > 0.0)
    {
        float d = saturate(dot(normalize(v_normal), u_rampLight.xyz) * 0.5 + 0.5);
        // Independent artist reference for the ramp coordinate only. Unlike
        // editing NORMAL, this never rotates the outline or the hair sheen.
        // Blend coordinates, not vectors: opposing directions remain finite.
        if (u_characterRampNormalGuide.w > 0.0)
        {
            float guideD = saturate(dot(u_characterRampNormalGuide.xyz,u_rampLight.xyz)*0.5+0.5);
            d = mix(d,guideD,u_characterRampNormalGuide.w);
        }
        // Explicit opt-in; preserve legacy arithmetic and protected face SDF.
        // Positive bias moves this vertex toward lit ramp bands; negative toward shadow.
        if (u_characterShadowBias.x > 0.0)
            d = saturate(d + v_shadow_bias*u_characterShadowBias.x);
        vec2 faceUv = v_uv;
        float faceRegionWeight = 1.0;
        if (u_characterOptions.w > 0.0 && u_characterFaceForward.w > 0.0)
        {
            vec2 minUv = u_characterFaceUvRect.xy;
            faceUv = (v_uv-minUv)/(u_characterFaceUvRect.zw-minUv);
            // Fade across one pixel at the atlas boundary; neighboring islands
            // use the ordinary surface lighting, not clamped face-field texels.
            vec2 edge = min(faceUv,vec2(1.0)-faceUv);
            vec2 footprint = max(abs(dFdx(faceUv))+abs(dFdy(faceUv)),vec2(0.0001));
            faceRegionWeight = saturate(min(edge.x/footprint.x,edge.y/footprint.y)+0.5);
        }
        if (u_characterOptions.w > 0.0)
        {
            vec2 a = texture2D(s_characterFace,faceUv).rg;
            vec2 b = texture2D(s_characterFace,vec2(1.0-faceUv.x,faceUv.y)).rg;
            float fieldD = FateFaceCoordinate(dot(u_rampLight.xyz,normalize(u_characterFaceForward.xyz)),
                dot(u_rampLight.xyz,normalize(u_characterFaceRight.xyz)),a.r,b.r,a.g,b.g,d,
                u_characterFaceField.x,u_characterFaceField.y,u_characterFaceField.z,u_characterFaceField.w);
            d = mix(d,fieldD,faceRegionWeight);
        }
        float derivative = abs(dFdx(d)) + abs(dFdy(d));
        float edges[7];
        float widths[7];
        for (int i = 0; i < 7; ++i)
        {
            edges[i] = u_rampStops[i].x;
            widths[i] = u_rampStops[i].y;
        }
        vec3 ramp = FateSampleRamp(d, derivative, int(u_rampOptions.x), u_rampColors, edges, widths, u_rampOptions.y);
        // Optional artist floor acts on the Face ramp multiplier only; the
        // authored albedo, alpha and directional field stay independent.
        if (u_characterOptions.w > 0.0 && u_characterFaceRight.w > 0.0)
        {
            const vec3 lumaWeights = vec3(0.2126,0.7152,0.0722);
            float y = dot(ramp,lumaWeights);
            const vec3 ceiling = max(ramp,vec3(1.0));
            float lift = saturate(max(0.0,u_characterFaceRight.w-y) /
                max(dot(ceiling,lumaWeights)-y,0.001));
            ramp = mix(ramp,ceiling,lift*faceRegionWeight);
        }
        // Explicit static artist ownership, unrelated to signed Face SDF.
        // Blend resolved ramp multipliers (not light directions/stops), so
        // a topology transition remains continuous even across cel bands.
        if (u_staticFaceOwnershipKey.w > 0.5)
        {
            float faceD = saturate(dot(normalize(v_normal),u_staticFaceOwnershipKey.xyz)*0.5+0.5);
            float faceDerivative = abs(dFdx(faceD))+abs(dFdy(faceD));
            vec3 faceRamp = FateSampleRamp(faceD,faceDerivative,int(u_rampOptions.x),u_rampColors,edges,widths,u_rampOptions.y)
                *u_staticFaceOwnershipTint.rgb;
            ramp = mix(ramp,faceRamp,saturate(v_face_ownership));
        }
        color.rgb *= ramp;
        // The signed face atlas R/G still controls the directional SDF.
        // Its optional B channel paints a separate attached shadow, e.g.
        // under the bangs, without changing alpha, the scene, eyes or hair.
        if (u_characterOptions.w > 0.0 && u_characterFacePaint.w > 0.0)
        {
            float painted = saturate(texture2D(s_characterFace,faceUv).b * u_characterFacePaint.w * faceRegionWeight);
            color.rgb *= mix(vec3(1.0),u_characterFacePaint.rgb,painted);
        }
    }
    if (u_characterOptions.z > 0.0)
    {
        // This authored eye overlay is already masked by its own texture alpha.
        // It contributes independently of the room light and never lights fully transparent texels.
        float catchlight = FateEyeCatchlight(color.a,u_characterOptions.z);
        color.rgb = mix(color.rgb,vec3(1.0,1.0,1.0),catchlight);
        color.a = color.a + (1.0-color.a)*catchlight;
    }
    if (u_characterHairBand.w > 0.0)
    {
        vec3 n = normalize(v_normal);
        vec3 light = normalize(u_rampLight.xyz);
        vec3 view = normalize(u_characterView.xyz - v_world * u_characterView.w);
        float mask = texture2D(s_characterHair, v_uv).r;
        vec3 bisector = light + view;
        float coord = saturate(dot(n,bisector) * inversesqrt(max(dot(bisector,bisector),0.0001)));
        float weight = FateHairWeight(coord,u_characterHairBand.x,u_characterHairBand.y,
            u_characterHairBand.z,mask,u_characterHairBand.w,FateHairGate(dot(n,light),dot(n,view)));
        // In anime art an authored stripe can remain on its UV-island
        // instead of behaving like a constantly moving CG glint. Retain
        // a mild actor-light response, and let the artist mix back the
        // original directional band. Legacy response=1 is unchanged.
        if (u_characterHairArt.w < 1.0)
        {
            float painted = mask*u_characterHairBand.w*mix(0.55,1.0,
                saturate(dot(n,light)*0.5+0.5));
            weight = mix(painted,weight,u_characterHairArt.w);
        }
        color.rgb += u_characterHairArt.rgb*weight;
    }
    if (u_characterInkParams.z > 0.0)
    {
        float footprint = (length(dFdx(v_uv)) + length(dFdy(v_uv))) * u_characterInkParams.w;
        float coverage = FateSurfaceInkCoverage(texture2D(s_characterInkDistance,v_uv).r,
            footprint,u_characterInkParams.x,u_characterInkParams.y);
        // Surface-bound graphic stroke. Existing alpha, depth and scene/
        // character illumination remain unchanged. Ink is never emissive.
        color.rgb *= mix(vec3(1.0),u_characterInkTint.rgb,saturate(coverage*u_characterInkParams.z));
    }
    if (u_characterImpact.x > 0.0)
    {
        float grey = dot(color.rgb,vec3(0.2126,0.7152,0.0722));
        grey = saturate((grey-0.5)*1.25+0.5);
        color.rgb = mix(color.rgb,vec3(grey),u_characterImpact.x);
    }
    if (u_characterReveal.w > 0.0)
        color.a *= u_characterReveal.w;
    // Exposure applies after all illustrated highlights/strokes, including eye
    // catchlight, hair sheen and impact colors. Alpha/depth are unchanged.
    color.rgb *= u_characterImpact.yzw;
    gl_FragColor = vec4(color.rgb, u_characterOptions.y > 0.0 ? color.a : 1.0);
}
