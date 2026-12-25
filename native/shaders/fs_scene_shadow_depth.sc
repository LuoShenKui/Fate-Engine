#include <bgfx_shader.sh>
void main()
{
    // The pass attaches a hardware depth target; color writes are disabled.
    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
}
