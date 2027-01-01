$input a_position, a_normal, a_texcoord0
$output v_normal, v_static_uv, v_scene_shadow, v_actor_shadow, v_peer_shadow, v_third_shadow, v_fourth_shadow
#include <bgfx_shader.sh>
uniform mat4 u_sceneShadowMatrix;
uniform mat4 u_actorShadowMatrix;
uniform mat4 u_peerShadowMatrix;
uniform mat4 u_thirdShadowMatrix;
uniform mat4 u_fourthShadowMatrix;
void main()
{
    vec4 world = mul(u_model[0], vec4(a_position, 1.0));
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));
    v_normal = mul(u_model[0], vec4(a_normal.xyz, 0.0)).xyz;
    v_static_uv = a_texcoord0.xy;
    v_scene_shadow = mul(u_sceneShadowMatrix, world);
    v_actor_shadow = mul(u_actorShadowMatrix, world);
    v_peer_shadow = mul(u_peerShadowMatrix, world);
    v_third_shadow = mul(u_thirdShadowMatrix, world);
    v_fourth_shadow = mul(u_fourthShadowMatrix, world);
}
