// SPDX-License-Identifier: MPL-2.0
#ifndef FATE_ANIME_MATERIAL_INCLUDED
#define FATE_ANIME_MATERIAL_INCLUDED
CBUFFER_START(UnityPerMaterial)
    float4 _BaseMap_ST;
    float4 _BaseColor;
    float _Cutoff;
    float _FateRampCount;
    float _FateRampAA;
    float4 _FateKeyDirectionWS;
    float _FateFaceEnabled;
    float4 _FateFaceForwardWS;
    float4 _FateFaceRightWS;
    float4 _FateFaceParams;
    float _FateDetailMode;
    float4 _FateEyeParams, _FateEyeFillColor, _FateEyeCatchColor;
    float4 _FateHairBandA, _FateHairBandB, _FateHairColorA, _FateHairColorB;
    float4 _FateOutlineParams, _FateOutlineShadowColor, _FateOutlineLitColor;
    float _FateArtEnabled;
    float4 _FateArtKeyDir, _FateArtKeyColor, _FateArtFillDir, _FateArtFillColor;
    float4 _FateArtRimDir, _FateArtRimColor, _FateArtBands, _FateArtEnvironment, _FateArtResponse;
    float4 _FateRampColors[8];
    float _FateRampEdges[7];
    float _FateRampSoft[7];
CBUFFER_END
#endif
