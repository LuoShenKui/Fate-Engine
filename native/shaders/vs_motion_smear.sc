$input a_position
$output v_smear

#include <bgfx_shader.sh>

uniform vec4 u_smearHead;
uniform vec4 u_smearTail;
uniform vec4 u_smearSide;

void main()
{
    float t = a_position.x;
    // Parameterized mesh, not a camera or image-history velocity filter.
    float taper = 1.0 - t;
    vec3 world = mix(u_smearHead.xyz, u_smearTail.xyz, t)
        + u_smearSide.xyz * a_position.y * taper * u_smearHead.w;
    gl_Position = mul(u_viewProj, vec4(world,1.0));
    v_smear = vec2(t, a_position.y);
}
