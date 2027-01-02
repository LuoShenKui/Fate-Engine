$input v_normal, v_uv, v_world, v_shadow_bias, v_face_ownership
#include <bgfx_shader.sh>
SAMPLER2D(s_characterBase, 0);
void main()
{
#if BGFX_SHADER_LANGUAGE_SPIRV
    // Pinned HLSL front end lowers these to SPIR-V ImageQueryLod x/y.
    // Q12 in two RGBA8 byte pairs, not an artistic color or fitted LOD.
    float selected = s_characterBaseTexture.CalculateLevelOfDetail(s_characterBaseSampler, v_uv);
    float unclamped = s_characterBaseTexture.CalculateLevelOfDetailUnclamped(s_characterBaseSampler, v_uv);
    if (!(selected >= 0.0 && selected <= 7.0 && unclamped >= 0.0 && unclamped <= 7.0)) {
        gl_FragColor = vec4(1.0);
        return;
    }
    float a = floor(selected * 4096.0 + 0.5);
    float b = floor(unclamped * 4096.0 + 0.5);
    float hiA = floor(a / 256.0);
    float hiB = floor(b / 256.0);
    gl_FragColor = vec4(hiA, a - hiA * 256.0, hiB, b - hiB * 256.0) / 255.0;
#else
#error Native mip128 LOD query diagnostic requires the Vulkan SPIR-V shader path
#endif
}
