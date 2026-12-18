$input v_normal

#include <bgfx_shader.sh>
#include "FateRamp.hlsl"

uniform vec4 u_geometryColor;
uniform vec4 u_rampColors[8];
uniform vec4 u_rampStops[7];
uniform vec4 u_rampLight;
uniform vec4 u_rampOptions;

void main()
{
    float d = saturate(dot(normalize(v_normal), u_rampLight.xyz) * 0.5 + 0.5);
    float derivative = abs(dFdx(d)) + abs(dFdy(d));
    vec3 multiplier = vec3(1.0, 1.0, 1.0);
    if (u_rampOptions.x > 0.0)
    {
        float edges[7];
        float widths[7];
        for (int i = 0; i < 7; ++i)
        {
            edges[i] = u_rampStops[i].x;
            widths[i] = u_rampStops[i].y;
        }
        multiplier = FateSampleRamp(d, derivative, int(u_rampOptions.x), u_rampColors,
            edges, widths, u_rampOptions.y);
    }
    gl_FragColor = vec4(u_geometryColor.rgb * multiplier, u_geometryColor.a);
}
