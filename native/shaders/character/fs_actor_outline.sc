$input v_uv
#include <bgfx_shader.sh>

SAMPLER2D(s_characterBase,0);
uniform vec4 u_actorOutlineInk;
uniform vec4 u_characterOptions;

void main()
{
    if (u_characterOptions.x >= 0.0 &&
        texture2D(s_characterBase,v_uv).a * u_characterOptions.y < u_characterOptions.x)
        discard;
    gl_FragColor = u_actorOutlineInk;
}
