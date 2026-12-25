$input v_uv
#include <bgfx_shader.sh>

SAMPLER2D(s_characterBase,0);
uniform vec4 u_actorOutlineInk;
uniform vec4 u_characterOptions;
uniform vec4 u_characterImpact;

void main()
{
    if (u_characterOptions.x >= 0.0 &&
        texture2D(s_characterBase,v_uv).a * u_characterOptions.y < u_characterOptions.x)
        discard;
    vec4 color = u_actorOutlineInk;
    if (u_characterImpact.x > 0.0)
    {
        float grey = dot(color.rgb,vec3(0.2126,0.7152,0.0722));
        grey = saturate((grey-0.5)*1.25+0.5);
        color.rgb = mix(color.rgb,vec3(grey),u_characterImpact.x);
    }
    // Exposure applies after all illustrated highlights/strokes, including eye
    // catchlight, hair sheen and impact colors. Alpha/depth are unchanged.
    color.rgb *= u_characterImpact.yzw;
    gl_FragColor = color;
}
