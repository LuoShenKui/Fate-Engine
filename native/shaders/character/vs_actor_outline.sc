$input a_position, a_normal, a_texcoord0, a_texcoord1
$output v_uv
#include <bgfx_shader.sh>
#include "FateOutline.hlsl"
#include "FateCameraCorrective.sh"

uniform vec4 u_actorOutlineViewport;
uniform vec4 u_actorOutlineLight;

void main()
{
    vec3 corrected=a_position;
    vec3 correctedNormal=a_normal;
    fateApplyCameraCorrective(corrected,correctedNormal);
    const vec4 position = vec4(corrected,1.0);
    const vec4 normal = vec4(correctedNormal,0.0);
    vec4 clip = mul(u_modelViewProj,position);
    const vec4 direction = mul(u_modelViewProj,normal);
    const vec3 worldNormal = mul(u_model[0],normal).xyz;
    const float ndl = dot(worldNormal,u_actorOutlineLight.xyz);
    const float pixels = FateOutlineWidth(u_actorOutlineViewport.z,u_actorOutlineViewport.w,ndl,a_texcoord1,u_actorOutlineLight.w);
    clip.xy += FateOutlineOffset(clip.x,clip.y,clip.w,direction.x,direction.y,direction.w,
        u_actorOutlineViewport.x,u_actorOutlineViewport.y,pixels);
    gl_Position = clip;
    v_uv = a_texcoord0;
}
