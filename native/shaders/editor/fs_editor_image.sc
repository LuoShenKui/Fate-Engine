$input v_texcoord0, v_color0
#include <bgfx_shader.sh>
SAMPLER2D(s_editorImage, 0);
uniform vec4 u_editorDisplayTransfer;

float ToSrgb(float linearValue)
{
    return linearValue <= 0.0031308 ? linearValue * 12.92 : 1.055 * pow(linearValue, 1.0 / 2.4) - 0.055;
}

void main()
{
    vec4 texel;
    if (u_editorDisplayTransfer.y > 0.0)
    {
        // Snap to the display-pixel cell before sampling all four source
        // texels. Fractional panel placement must not change their weights.
        vec2 dims = u_editorDisplayTransfer.yz;
        vec2 cell = min(floor(v_texcoord0 * dims),dims - vec2_splat(1.0));
        vec2 lo = (cell + vec2_splat(0.25)) / dims;
        vec2 hi = (cell + vec2_splat(0.75)) / dims;
        texel = 0.25 * (texture2D(s_editorImage,lo) +
            texture2D(s_editorImage,vec2(hi.x,lo.y)) +
            texture2D(s_editorImage,vec2(lo.x,hi.y)) + texture2D(s_editorImage,hi));
    }
    else
        texel = texture2D(s_editorImage, v_texcoord0);
    if (u_editorDisplayTransfer.x > 0.0)
        texel.rgb = vec3(ToSrgb(texel.r),ToSrgb(texel.g),ToSrgb(texel.b));
    gl_FragColor = v_color0 * texel;
}
