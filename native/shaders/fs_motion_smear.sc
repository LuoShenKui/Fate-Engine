$input v_smear

#include <bgfx_shader.sh>

uniform vec4 u_smearPaint;
uniform vec4 u_actorEffectExposure;

void main()
{
    // A firm graphic center and a quieter trailing tip, not temporal blur.
    float pigment = (1.0 - smoothstep(0.55, 1.0, v_smear.x))
        * (1.0 - smoothstep(0.80, 1.0, abs(v_smear.y)));
    gl_FragColor = vec4(u_smearPaint.rgb * u_actorEffectExposure.rgb, u_smearPaint.a * pigment);
}
