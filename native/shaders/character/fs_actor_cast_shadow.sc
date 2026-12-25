$input v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_characterBase, 0);
uniform vec4 u_actorCastOptions; // authored cutoff, base alpha
void main()
{
    if (u_actorCastOptions.x >= 0.0 &&
        texture2D(s_characterBase, v_uv).a * u_actorCastOptions.y < u_actorCastOptions.x)
        discard;
    // Only depth is written. No role key, colors, outlines or effects.
    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
}
