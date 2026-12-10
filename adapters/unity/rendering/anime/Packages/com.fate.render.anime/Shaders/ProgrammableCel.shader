// SPDX-License-Identifier: MPL-2.0
Shader "Fate/Anime/ProgrammableCel"
{
    Properties
    {
        _BaseMap ("Base Map", 2D) = "white" {}
        _BaseColor ("Base Color", Color) = (1,1,1,1)
        _Cutoff ("Alpha Cutoff", Range(0,1)) = 0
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
            TEXTURE2D(_BaseMap);
            SAMPLER(sampler_BaseMap);
            CBUFFER_START(UnityPerMaterial)
                float4 _BaseMap_ST;
                float4 _BaseColor;
                float _Cutoff;
                float _FateRampCount;
                float _FateRampAA;
                float4 _FateKeyDirectionWS;
                float4 _FateRampColors[8];
                float _FateRampEdges[7];
                float _FateRampSoft[7];
            CBUFFER_END
            struct Attributes { float4 positionOS : POSITION; float3 normalOS : NORMAL; float2 uv : TEXCOORD0; };
            struct Varyings { float4 positionCS : SV_POSITION; float3 normalWS : TEXCOORD0; float2 uv : TEXCOORD1; };
            Varyings Vert(Attributes v)
            {
                Varyings o;
                o.positionCS = TransformObjectToHClip(v.positionOS.xyz);
                o.normalWS = TransformObjectToWorldNormal(v.normalOS);
                o.uv = TRANSFORM_TEX(v.uv, _BaseMap);
                return o;
            }
            half4 Frag(Varyings i) : SV_Target
            {
                float4 baseColor = SAMPLE_TEXTURE2D(_BaseMap,sampler_BaseMap,i.uv) * _BaseColor;
                clip(baseColor.a - _Cutoff);
                // NPR 直接解释光方向；不调用 BRDF 或以 PBR 光照结果为输入。
                float d = saturate(dot(normalize(i.normalWS), normalize(_FateKeyDirectionWS.xyz)) * 0.5 + 0.5);
                float derivative = fwidth(d);
                // 未绑定配置时保持明显的诊断色，而非默默显示黑色。
                if (_FateRampCount < 1 || _FateRampCount > 8) return half4(1,0,1,1);
                float3 rgb = FateSampleRamp(d, derivative, (int)_FateRampCount, _FateRampColors,
                                            _FateRampEdges, _FateRampSoft, _FateRampAA);
                return half4(baseColor.rgb * rgb, 1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
