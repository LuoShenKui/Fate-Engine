$input a_position, a_normal
$output v_normal

#include <bgfx_shader.sh>

void main()
{
    // Transform the mesh position using bgfx's standard model-view-projection matrix.
    gl_Position = mul(u_modelViewProj, vec4(a_position, 1.0));

    // The sample vertex format stores normals in the [0, 1] range; decode to [-1, 1].
    v_normal = normalize(a_normal.xyz * 2.0 - 1.0);
}
