$input v_normal, v_uv, v_world
#include <bgfx_shader.sh>
#include "FateRamp.hlsl"
#include "FateCharacterDetail.hlsl"
#include "FateFaceSdf.hlsl"
SAMPLER2D(s_characterBase, 0);
SAMPLER2D(s_characterHair, 1);
SAMPLER2D(s_characterFace, 2);
uniform vec4 u_characterFaceField;
uniform vec4 u_characterFaceRight;
uniform vec4 u_characterFaceForward;
uniform vec4 u_characterHairBand;
uniform vec4 u_characterView;
uniform vec4 u_geometryColor;
uniform vec4 u_characterOptions;
uniform vec4 u_rampColors[8];
uniform vec4 u_rampStops[7];
uniform vec4 u_rampLight;
uniform vec4 u_rampOptions;
void main()
{
    vec4 color = texture2D(s_characterBase, v_uv) * u_geometryColor;
    if (u_characterOptions.x >= 0.0 && color.a < u_characterOptions.x)
        discard;
    if (u_rampOptions.x > 0.0)
    {
        float d = saturate(dot(normalize(v_normal), u_rampLight.xyz) * 0.5 + 0.5);
        if (u_characterOptions.w > 0.0)
        {
            vec2 a = texture2D(s_characterFace,v_uv).rg;
            vec2 b = texture2D(s_characterFace,vec2(1.0-v_uv.x,v_uv.y)).rg;
            d = FateFaceCoordinate(dot(u_rampLight.xyz,normalize(u_characterFaceForward.xyz)),
                dot(u_rampLight.xyz,normalize(u_characterFaceRight.xyz)),a.r,b.r,a.g,b.g,d,
                u_characterFaceField.x,u_characterFaceField.y,u_characterFaceField.z,u_characterFaceField.w);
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
            ramp = mix(ramp,ceiling,lift);
        }
        color.rgb *= ramp;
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
        color.rgb += vec3(0.21,0.33,0.53)*weight;
    }
    gl_FragColor = vec4(color.rgb, u_characterOptions.y > 0.0 ? color.a : 1.0);
}
