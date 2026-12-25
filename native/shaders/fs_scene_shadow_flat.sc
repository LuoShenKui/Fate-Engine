$input v_normal, v_scene_shadow, v_actor_shadow, v_peer_shadow
#include <bgfx_shader.sh>
#include "FateStaticLight.sh"
#include "FateSceneShadow.sh"
uniform vec4 u_geometryColor;
void main()
{
    gl_FragColor = vec4(u_geometryColor.rgb * FateStaticLight(v_normal)
        * FateSceneShadow(v_scene_shadow, v_actor_shadow, v_peer_shadow, v_normal), u_geometryColor.a);
}
