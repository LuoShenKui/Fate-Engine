$input v_normal

#include <bgfx_shader.sh>
#include "FateStaticLight.sh"

uniform vec4 u_geometryColor;

void main()
{
    gl_FragColor = vec4(u_geometryColor.rgb * FateStaticLight(v_normal), u_geometryColor.a);
}
