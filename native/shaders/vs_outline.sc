$input a_position

#include <bgfx_shader.sh>
#include "FateOutline.hlsl"

uniform vec4 u_outlineViewport;
uniform vec4 u_rampLight;

void main()
{
    // The closed box proxy uses its unit-cube corner directions for a continuous hull.
    vec4 clip = mul(u_modelViewProj, vec4(a_position, 1.0));
    vec4 direction = mul(u_modelViewProj, vec4(a_position, 0.0));
    vec3 worldDirection = normalize(mul(u_model[0], vec4(a_position, 0.0)).xyz);
    float width = FateOutlineWidth(u_outlineViewport.z, u_outlineViewport.w,
        dot(worldDirection, u_rampLight.xyz), 1.0, 0.0);
    clip.xy += FateOutlineOffset(clip.x, clip.y, clip.w, direction.x, direction.y, direction.w,
        u_outlineViewport.x, u_outlineViewport.y, width);
    gl_Position = clip;
}
