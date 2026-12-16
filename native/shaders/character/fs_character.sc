$input v_normal, v_uv, v_world
#include <bgfx_shader.sh>
#include "FateRamp.hlsl"
#include "FateCharacterDetail.hlsl"
SAMPLER2D(s_characterBase, 0);
SAMPLER2D(s_characterHair, 1);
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
        float derivative = abs(dFdx(d)) + abs(dFdy(d));
        float edges[7];
        float widths[7];
        for (int i = 0; i < 7; ++i)
        {
            edges[i] = u_rampStops[i].x;
            widths[i] = u_rampStops[i].y;
        }
        color.rgb *= FateSampleRamp(d, derivative, int(u_rampOptions.x), u_rampColors, edges, widths, u_rampOptions.y);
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
