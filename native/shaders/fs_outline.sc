#include <bgfx_shader.sh>

uniform vec4 u_outlineInk;

void main()
{
    gl_FragColor = u_outlineInk;
}
