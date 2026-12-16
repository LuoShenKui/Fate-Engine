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
    vec4 texel = texture2D(s_editorImage, v_texcoord0);
    if (u_editorDisplayTransfer.x > 0.0)
        texel.rgb = vec3(ToSrgb(texel.r),ToSrgb(texel.g),ToSrgb(texel.b));
    gl_FragColor = v_color0 * texel;
}
