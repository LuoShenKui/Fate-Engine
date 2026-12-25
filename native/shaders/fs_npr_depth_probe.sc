$input v_normal
#include <bgfx_shader.sh>
SAMPLER2D(s_occluderDepth, 0);
uniform vec4 u_occluderProbe;
// Probe reads a separate render target, never the current framebuffer depth.
void main()
{
    vec2 uv = gl_FragCoord.xy*u_occluderProbe.xy;
    if (u_occluderProbe.z > 0.5)
        uv.y = 1.0-uv.y;
    float depth = texture2D(s_occluderDepth,uv).r;
    // Encode depth into a grayscale readback for the engine's Vulkan gate.
    float bits = floor(depth*65535.0+0.5);
    float high = floor(bits/256.0);
    vec3 packed = vec3(high,bits-high*256.0,0.0)/255.0;
    gl_FragColor = vec4(mix(vec3(depth),packed,u_occluderProbe.w),1.0);
}
