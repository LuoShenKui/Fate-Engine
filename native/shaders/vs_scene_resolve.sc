$input a_position, a_texcoord0
$output v_static_uv
#include <bgfx_shader.sh>
void main()
{
    gl_Position = mul(u_viewProj, vec4(a_position.xyz, 1.0));
    v_static_uv = a_texcoord0.xy;
}
