$input v_static_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_sceneResolve, 0);
uniform vec4 u_sceneResolveSize;
void main()
{
    // Four distinct single-sample raster texels, all in linear light.
    // The native SRGB swap chain transfers the resolved color only once.
    vec2 dims = u_sceneResolveSize.xy;
    vec2 cell = clamp(floor(v_static_uv*dims),vec2_splat(0.0),dims-vec2_splat(1.0));
    vec2 lo = (cell+vec2_splat(0.25))/dims;
    vec2 hi = (cell+vec2_splat(0.75))/dims;
    gl_FragColor = 0.25*(texture2D(s_sceneResolve,lo)+texture2D(s_sceneResolve,vec2(hi.x,lo.y))+
        texture2D(s_sceneResolve,vec2(lo.x,hi.y))+texture2D(s_sceneResolve,hi));
}
