$input v_ribbon

#include <bgfx_shader.sh>

uniform vec4 u_actorEffectExposure;

void main()
{
    float core = 1.0 - smoothstep(0.14, 0.50, abs(v_ribbon.y - 0.50));
    vec3 pigment = mix(vec3(0.23, 0.47, 0.94), vec3(0.84, 0.94, 1.0), core);
    float coverage = core * (1.0 - smoothstep(0.65, 1.0, v_ribbon.x));
    gl_FragColor = vec4(pigment * u_actorEffectExposure.rgb, 0.76 * coverage * v_ribbon.z);
}
