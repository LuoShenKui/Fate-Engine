$input v_normal, v_static_uv

#include <bgfx_shader.sh>
#include "FateStaticLight.sh"

uniform vec4 u_geometryColor;
uniform vec4 u_staticBlend;
SAMPLER2D(s_staticAlbedo, 0);

void main()
{
    vec4 albedo = texture2D(s_staticAlbedo, v_static_uv);
    float alpha = mix(1.0, albedo.a, u_staticBlend.x) * u_geometryColor.a;
    gl_FragColor = vec4(albedo.rgb * u_geometryColor.rgb * FateStaticLight(v_normal), alpha);
}
