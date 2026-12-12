// SPDX-License-Identifier: MPL-2.0
#ifndef FATE_OUTLINE_INCLUDED
#define FATE_OUTLINE_INCLUDED
// Width in render-target pixels. Vertex alpha is opt-in; litWeight=0 means
// shadow side, 1 means illuminated side. Interpolate widths, not geometry scale.
float FateOutlineWidth(float shadowPixels,float litPixels,float ndl,float vertexAlpha,float useVertexAlpha)
{
    float t=saturate(ndl*0.5f+0.5f);
    float weight=1.0f+(saturate(vertexAlpha)-1.0f)*saturate(useVertexAlpha);
    return max(0.0f,(shadowPixels+(litPixels-shadowPixels)*t)*weight);
}
// Differentiate clip.xy / clip.w along a world-space normal projected as a
// direction (w=0 before projection). Normalize in PIXEL space, then convert
// back to clip space. The common factor 1/w cancels during normalization.
// Return zero for near/behind-camera or degenerate projection. The caller
// suppresses these vertices; no huge extrusion near a projection singularity.
float2 FateOutlineOffset(float x,float y,float w,float dx,float dy,float dw,
                         float screenW,float screenH,float pixels)
{
    if(w<=0.0001f || screenW<=0.0f || screenH<=0.0f || pixels<=0.0f) return float2(0,0);
    float px=(dx-x/w*dw)*screenW;
    float py=(dy-y/w*dw)*screenH;
    float len2=px*px+py*py;
    if(len2<=0.00000001f) return float2(0,0);
    float factor=2.0f*w*pixels/sqrt(len2);
    return float2(px*factor/screenW,py*factor/screenH);
}
#endif
