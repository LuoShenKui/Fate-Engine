$input a_position, a_texcoord0
$output v_ribbon

#include <bgfx_shader.sh>

void main()
{
    gl_Position = mul(u_viewProj, vec4(a_position, 1.0));
    v_ribbon = a_texcoord0;
}
