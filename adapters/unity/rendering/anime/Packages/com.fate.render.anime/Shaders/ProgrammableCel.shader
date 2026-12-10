// SPDX-License-Identifier: MPL-2.0
Shader "Fate/Anime/ProgrammableCel"
{
    Properties
    {
        _BaseMap ("Base Map", 2D) = "white" {}
        _BaseColor ("Base Color", Color) = (1,1,1,1)
        _Cutoff ("Alpha Cutoff", Range(0,1)) = 0
        [NoScaleOffset] _FateFaceMap ("Face threshold R / protection G", 2D) = "black" {}
        [HideInInspector] _FateFaceEnabled ("Face enabled", Float) = 0
        [HideInInspector] _FateFaceForwardWS ("Head forward", Vector) = (0,0,1,0)
        [HideInInspector] _FateFaceRightWS ("Head right", Vector) = (1,0,0,0)
        [HideInInspector] _FateFaceParams ("Softness / seam / shadow / lit", Vector) = (0.02,0.08,0.25,0.85)
        [HideInInspector] _FateDetailMode ("Detail mode", Float) = 0
        [NoScaleOffset] _FateEyeMap ("Eye iris R / catchlight G / fill B", 2D) = "black" {}
        [HideInInspector] _FateEyeParams ("Iris floor / fill / catchlight", Vector) = (0.65,0.3,1,0)
        [HideInInspector] _FateEyeFillColor ("Eye fill linear RGB", Vector) = (0.15,0.55,1,0)
        [HideInInspector] _FateEyeCatchColor ("Catchlight linear RGB", Vector) = (1,1,1,0)
        [NoScaleOffset] _FateHairMap ("Hair direction RG / primary B / secondary A", 2D) = "black" {}
        [HideInInspector] _FateHairBandA ("Hair A center / width / softness / strength", Vector) = (0,0.1,0.02,0.5)
        [HideInInspector] _FateHairBandB ("Hair B center / width / softness / strength", Vector) = (0.35,0.055,0.02,0.25)
        [HideInInspector] _FateHairColorA ("Hair primary linear RGB", Vector) = (1,1,1,0)
        [HideInInspector] _FateHairColorB ("Hair secondary linear RGB", Vector) = (1,1,1,0)
        _FateRampCount ("Ramp count", Float) = 0
        _FateRampAA ("Ramp AA", Float) = 1
        _FateKeyDirectionWS ("Artistic light direction", Vector) = (0,0,1,0)
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" "Queue"="Geometry" }
        Pass
        {
            Name "AnimeForward"
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Back
            ZWrite On
            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "FateRamp.hlsl"
            #include "FateFaceSdf.hlsl"
            #include "FateCharacterDetail.hlsl"
            TEXTURE2D(_BaseMap);
            SAMPLER(sampler_BaseMap);
            TEXTURE2D(_FateFaceMap);
            SAMPLER(sampler_FateFaceMap);
            TEXTURE2D(_FateEyeMap); SAMPLER(sampler_FateEyeMap);
            TEXTURE2D(_FateHairMap); SAMPLER(sampler_FateHairMap);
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
                float4 _FateRampColors[8];
                float _FateRampEdges[7];
                float _FateRampSoft[7];
            CBUFFER_END
            struct Attributes { float4 positionOS : POSITION; float3 normalOS : NORMAL; float2 uv : TEXCOORD0; float4 tangentOS : TANGENT; };
            struct Varyings { float4 positionCS : SV_POSITION; float3 normalWS : TEXCOORD0; float2 uv : TEXCOORD1; float2 faceUV : TEXCOORD2; float3 positionWS : TEXCOORD3; float4 tangentWS : TEXCOORD4; };
            Varyings Vert(Attributes v)
            {
                Varyings o;
                o.positionCS = TransformObjectToHClip(v.positionOS.xyz);
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.uv = TRANSFORM_TEX(v.uv, _BaseMap);
                o.faceUV = v.uv; // authored data maps are independent of base-map tiling
                o.positionWS = TransformObjectToWorld(v.positionOS.xyz);
                // Do not normalize missing tangents: the fragment path explicitly rejects them.
                o.tangentWS = float4(TransformObjectToWorldDir(v.tangentOS.xyz, false), v.tangentOS.w * GetOddNegativeScale());
                return o;
            }
            half4 Frag(Varyings i) : SV_Target
            {
                float4 baseColor = SAMPLE_TEXTURE2D(_BaseMap,sampler_BaseMap,i.uv) * _BaseColor;
                clip(baseColor.a - _Cutoff);
                // NPR 直接解释光方向；不调用 BRDF 或以 PBR 光照结果为输入。
                float3 key = normalize(_FateKeyDirectionWS.xyz);
                float d = saturate(dot(normalize(i.normalWS), key) * 0.5 + 0.5);
                // Only an explicitly bound Skin/Face slot opts into the threshold field.
                if (_FateFaceEnabled > 0.5)
                {
                    float2 a = SAMPLE_TEXTURE2D(_FateFaceMap, sampler_FateFaceMap, i.faceUV).rg;
                    float2 b = SAMPLE_TEXTURE2D(_FateFaceMap, sampler_FateFaceMap, float2(1.0-i.faceUV.x, i.faceUV.y)).rg;
                    d = FateFaceCoordinate(dot(key,_FateFaceForwardWS.xyz), dot(key,_FateFaceRightWS.xyz),
                        a.r,b.r,a.g,b.g,d,_FateFaceParams.x,_FateFaceParams.y,_FateFaceParams.z,_FateFaceParams.w);
                }
                float derivative = fwidth(d);
                // 未绑定配置时保持明显的诊断色，而非默默显示黑色。
                if (_FateRampCount < 1 || _FateRampCount > 8) return half4(1,0,1,1);
                float3 rgb = FateSampleRamp(d, derivative, (int)_FateRampCount, _FateRampColors,
                                            _FateRampEdges, _FateRampSoft, _FateRampAA);
                float3 surface = baseColor.rgb * rgb;
                // Eye masks are artistic features, not a physically based reflection model.
                if (_FateDetailMode > 0.5 && _FateDetailMode < 1.5)
                {
                    float3 m = SAMPLE_TEXTURE2D(_FateEyeMap,sampler_FateEyeMap,i.faceUV).rgb;
                    float3 floorRGB = float3(FateEyeFloor(rgb.r,m.r,_FateEyeParams.x),
                        FateEyeFloor(rgb.g,m.r,_FateEyeParams.x), FateEyeFloor(rgb.b,m.r,_FateEyeParams.x));
                    surface = baseColor.rgb * floorRGB + _FateEyeFillColor.rgb * FateEyeFill(m.r,m.b,_FateEyeParams.y);
                    surface = lerp(surface,_FateEyeCatchColor.rgb,FateEyeCatchlight(m.g,_FateEyeParams.z));
                }
                else if (_FateDetailMode >= 1.5)
                {
                    // Rebuild an orthogonal tangent frame after interpolation. Mirrored transforms
                    // use tangent handedness; missing/degenerate tangents leave the ramp untouched.
                    float3 n = normalize(i.normalWS);
                    float3 t = i.tangentWS.xyz - n * dot(n,i.tangentWS.xyz);
                    float t2 = dot(t,t);
                    float3 view = GetWorldSpaceNormalizeViewDir(i.positionWS);
                    float3 halfDir = key + view;
                    float h2 = dot(halfDir,halfDir);
                    if (t2 > 1e-8 && abs(i.tangentWS.w) > 0.5 && h2 > 1e-8)
                    {
                        t *= rsqrt(t2);
                        float3 bitangent = cross(n,t) * (i.tangentWS.w < 0 ? -1 : 1);
                        float4 m = SAMPLE_TEXTURE2D(_FateHairMap,sampler_FateHairMap,i.faceUV);
                        float2 flow = m.rg * 2.0 - 1.0;
                        float f2 = FateHairFlowLengthSquared(flow.x,flow.y);
                        if (f2 > 0.0004) t = (t*flow.x + bitangent*flow.y)*rsqrt(f2);
                        float coord = clamp(dot(t,halfDir*rsqrt(h2)),-1.0,1.0);
                        float gate = FateHairGate(dot(n,key),dot(n,view));
                        float a = FateHairWeight(coord,_FateHairBandA.x,_FateHairBandA.y,_FateHairBandA.z,m.b,_FateHairBandA.w,gate);
                        float b = FateHairWeight(coord,_FateHairBandB.x,_FateHairBandB.y,_FateHairBandB.z,m.a,_FateHairBandB.w,gate);
                        surface += _FateHairColorA.rgb*a + _FateHairColorB.rgb*b;
                    }
                }
                return half4(surface, 1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
