$input v_normal

#include <bgfx_shader.sh>

// Directional light vector supplied by the runtime as a vec4 uniform.
uniform vec4 u_lightDir;

void main()
{
    // Calculate diffuse intensity and clamp the unlit hemisphere to zero.
    float ndotl = max(dot(normalize(v_normal), normalize(u_lightDir.xyz)), 0.0);

    // Quantize diffuse light into three cel-shading bands.
    float ramp = ndotl > 0.75 ? 1.0 : (ndotl > 0.35 ? 0.62 : 0.28);

    // Use a fixed warm base color for the first compiler smoke test.
    vec3 baseColor = vec3(0.92, 0.52, 0.36);
    gl_FragColor = vec4(baseColor * ramp, 1.0);
}
