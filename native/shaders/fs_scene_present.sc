$input v_static_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_sceneResolve, 0);
// One exact logical scene texel. No filtering, additional lighting,
// 2x reduction, gamma conversion or post-processing here. The actual
// linear-scene native sRGB swapchain supplies the sole display transfer.
void main()
{
    gl_FragColor = texture2D(s_sceneResolve, v_static_uv);
}
