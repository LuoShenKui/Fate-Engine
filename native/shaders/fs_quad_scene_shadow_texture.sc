$input v_normal, v_static_uv, v_scene_shadow, v_actor_shadow, v_peer_shadow, v_third_shadow, v_fourth_shadow
#include <bgfx_shader.sh>
#include "FateStaticLight.sh"
#include "FateQuadSceneShadow.sh"
uniform vec4 u_geometryColor;
SAMPLER2D(s_staticAlbedo, 0);
void main()
{
    vec4 albedo = texture2D(s_staticAlbedo, v_static_uv);
    gl_FragColor = vec4(albedo.rgb * u_geometryColor.rgb * FateStaticLight(v_normal)
        * FateQuadSceneShadow(v_scene_shadow, v_actor_shadow, v_peer_shadow, v_third_shadow, v_fourth_shadow, v_normal), u_geometryColor.a);
}
