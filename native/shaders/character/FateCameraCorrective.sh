uniform vec4 u_cameraCorrection[4];

// Shared by color, depth/stencil silhouette, and backface ink. Unselected
// draws and neutral/rear views set amount to zero and bypass all arithmetic.
void fateApplyCameraCorrective(inout vec3 position, inout vec3 normal)
{
    float amplitude = u_cameraCorrection[0].w;
    if (amplitude == 0.0)
        return;
    vec3 offset = position - u_cameraCorrection[0].xyz;
    vec3 bx = u_cameraCorrection[1].xyz;
    vec3 by = u_cameraCorrection[2].xyz;
    vec3 bz = u_cameraCorrection[3].xyz;
    vec3 q = vec3(dot(offset,bx)*u_cameraCorrection[1].w,
        dot(offset,by)*u_cameraCorrection[2].w,dot(offset,bz)*u_cameraCorrection[3].w);
    float window = 1.0-dot(q,q);
    if (window <= 0.0)
        return;
    vec3 gradient = (-4.0 * amplitude * window) * (q.x*bx*u_cameraCorrection[1].w +
        q.y*by*u_cameraCorrection[2].w + q.z*bz*u_cameraCorrection[3].w);
    position += amplitude * window * window * bx;
    normal = normalize(normal - gradient * (dot(bx,normal) / (1.0+dot(gradient,bx))));
}
