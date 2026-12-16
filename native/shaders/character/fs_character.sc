$input v_normal, v_uv
#include <bgfx_shader.sh>
#include "FateRamp.hlsl"
SAMPLER2D(s_characterBase, 0);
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
    gl_FragColor = vec4(color.rgb, u_characterOptions.y > 0.0 ? color.a : 1.0);
}
