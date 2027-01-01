// Fourth independent bounded world receiver. The original static/pair/trio
// PCF paths remain exact; only extend the same coverage/tint union.
#include "FateTrioSceneShadow.sh"
SAMPLER2D(s_fourthShadowDepth, 5);
uniform vec4 u_fourthShadowMap;
float FateFourthShadowCoverage(vec3 projected, vec2 gradient, float ndl)
{
    if (u_fourthShadowMap.y < 0.5) return 0.0;
    vec2 uv=projected.xy;
    if (uv.x<=0.0 || uv.y<=0.0 || uv.x>=1.0 || uv.y>=1.0 || projected.z<=0.0 || projected.z>=1.0) return 0.0;
    float bias=u_fourthShadowMap.z*(1.0+(1.0-ndl));
    float stepUv=u_fourthShadowMap.x*u_sceneShadowTint.w;
    float blocked=0.0;
    for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x){
        vec2 lookup=uv+vec2(float(x),float(y))*stepUv;
        if(lookup.x>0.0&&lookup.y>0.0&&lookup.x<1.0&&lookup.y<1.0)
            blocked+=step(texture2D(s_fourthShadowDepth,lookup).r,
                FateShadowReceiverDepth(projected,gradient,lookup,u_fourthShadowMap.x,bias));
    }
    return blocked;
}
vec3 FateQuadSceneShadow(vec4 sceneClip,vec4 actorClip,vec4 peerClip,vec4 thirdClip,vec4 fourthClip,vec3 normal)
{
    vec3 projected=FateShadowProjection(fourthClip);
    vec2 gradient=FateShadowReceiverGradient(projected);
    float ndl=saturate(dot(normalize(normal),u_rampLight.xyz));
    vec3 existing=FateTrioSceneShadow(sceneClip,actorClip,peerClip,thirdClip,normal);
    float amount=u_sceneShadowParams.x*FateFourthShadowCoverage(projected,gradient,ndl)/9.0;
    return min(existing,mix(vec3(1.0,1.0,1.0),u_sceneShadowTint.rgb,amount));
}
