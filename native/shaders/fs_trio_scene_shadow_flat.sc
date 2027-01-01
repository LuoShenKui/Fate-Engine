$input v_normal, v_scene_shadow, v_actor_shadow, v_peer_shadow, v_third_shadow
#include <bgfx_shader.sh>
#include "FateStaticLight.sh"
#include "FateTrioSceneShadow.sh"
uniform vec4 u_geometryColor;
void main()
{
    gl_FragColor = vec4(u_geometryColor.rgb * FateStaticLight(v_normal)
        * FateTrioSceneShadow(v_scene_shadow, v_actor_shadow, v_peer_shadow, v_third_shadow, v_normal), u_geometryColor.a);
}
