$input a_position, a_normal, a_texcoord0, a_texcoord2, a_texcoord3
$output v_normal, v_uv, v_world, v_shadow_bias, v_face_ownership
#include <bgfx_shader.sh>
#include "FateCameraCorrective.sh"
void main()
{
    vec3 position=a_position;
    vec3 normal=a_normal;
    fateApplyCameraCorrective(position,normal);
    gl_Position = mul(u_modelViewProj, vec4(position, 1.0));
    v_normal = mul(u_model[0],vec4(normal,0.0)).xyz;
    v_world = mul(u_model[0],vec4(position,1.0)).xyz;
    v_uv = a_texcoord0;
    v_shadow_bias = a_texcoord2;
    v_face_ownership = a_texcoord3;
}
