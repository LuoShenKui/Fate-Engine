$input a_position, a_texcoord0
$output v_uv
#include <bgfx_shader.sh>
void main()
{
    // Same published skinned vertex stream as color. View-dependent face
    // correction is intentionally absent: a camera orbit cannot move a
    // real world-space cast shadow.
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    v_uv = a_texcoord0;
}
