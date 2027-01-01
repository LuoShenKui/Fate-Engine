// Existing static and two local receiver paths unchanged. The third
// independent local map uses identical receiver-plane PCF and tint semantics.
#include "FateSceneShadow.sh"
SAMPLER2D(s_thirdShadowDepth, 4);
uniform vec4 u_thirdShadowMap;
float FateThirdShadowCoverage(vec3 projected, vec2 gradient, float ndl)
{
    if (u_thirdShadowMap.y < 0.5) return 0.0;
    vec2 uv=projected.xy;
    if (uv.x<=0.0 || uv.y<=0.0 || uv.x>=1.0 || uv.y>=1.0 || projected.z<=0.0 || projected.z>=1.0) return 0.0;
    float bias=u_thirdShadowMap.z*(1.0+(1.0-ndl));
    float stepUv=u_thirdShadowMap.x*u_sceneShadowTint.w;
    float blocked=0.0;
    for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x){
        vec2 lookup=uv+vec2(float(x),float(y))*stepUv;
        if(lookup.x>0.0&&lookup.y>0.0&&lookup.x<1.0&&lookup.y<1.0)
            blocked+=step(texture2D(s_thirdShadowDepth,lookup).r,
                FateShadowReceiverDepth(projected,gradient,lookup,u_thirdShadowMap.x,bias));
    }
    return blocked;
}
vec3 FateTrioSceneShadow(vec4 sceneClip,vec4 actorClip,vec4 peerClip,vec4 thirdClip,vec3 normal)
{
    vec3 projected=FateShadowProjection(thirdClip);
    vec2 gradient=FateShadowReceiverGradient(projected);
    float ndl=saturate(dot(normalize(normal),u_rampLight.xyz));
    vec3 existing=FateSceneShadow(sceneClip,actorClip,peerClip,normal);
    float amount=u_sceneShadowParams.x*FateThirdShadowCoverage(projected,gradient,ndl)/9.0;
    // Validated tint in [0,1] makes component-wise min precisely the union
    // of maximum coverage, not multiplication of overlapping shadows.
    return min(existing,mix(vec3(1.0,1.0,1.0),u_sceneShadowTint.rgb,amount));
}
