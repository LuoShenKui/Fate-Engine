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
        [HideInInspector] _FateOutlineParams ("Shadow px / lit px / vertex alpha / enabled", Vector) = (0,0,0,0)
        [HideInInspector] _FateOutlineShadowColor ("Shadow ink linear RGB", Vector) = (0.035,0.018,0.055,0)
        [HideInInspector] _FateOutlineLitColor ("Lit ink linear RGB", Vector) = (0.12,0.06,0.15,0)
        [HideInInspector] _FateArtEnabled ("Art lighting enabled", Float) = 0
        [HideInInspector] _FateArtKeyDir ("Art key direction", Vector) = (0,0,1,0)
        [HideInInspector] _FateArtKeyColor ("Art key RGB / strength", Vector) = (1,1,1,1)
        [HideInInspector] _FateArtFillDir ("Art fill direction", Vector) = (0,0,1,0)
        [HideInInspector] _FateArtFillColor ("Art fill RGB / strength", Vector) = (1,1,1,0)
        [HideInInspector] _FateArtRimDir ("Art rim direction", Vector) = (0,0,1,0)
        [HideInInspector] _FateArtRimColor ("Art rim RGB / strength", Vector) = (1,1,1,0)
        [HideInInspector] _FateArtBands ("Fill edge / soft / rim edge / soft", Vector) = (0.5,0.05,0.7,0.05)
        [HideInInspector] _FateArtEnvironment ("Environment RGB / weight", Vector) = (1,1,1,0)
        [HideInInspector] _FateArtResponse ("Key / fill / rim / environment", Vector) = (1,1,1,1)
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
            #include "FateArtLighting.hlsl"
            TEXTURE2D(_BaseMap);
            SAMPLER(sampler_BaseMap);
            TEXTURE2D(_FateFaceMap);
            SAMPLER(sampler_FateFaceMap);
            TEXTURE2D(_FateEyeMap); SAMPLER(sampler_FateEyeMap);
            TEXTURE2D(_FateHairMap); SAMPLER(sampler_FateHairMap);
            #include "FateAnimeMaterial.hlsl"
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
                float3 key = normalize(_FateArtEnabled > 0.5 ? _FateArtKeyDir.xyz : _FateKeyDirectionWS.xyz);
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
                float catchlight = 0.0;
                // Eye masks are artistic features, not a physically based reflection model.
                if (_FateDetailMode > 0.5 && _FateDetailMode < 1.5)
                {
                    float3 m = SAMPLE_TEXTURE2D(_FateEyeMap,sampler_FateEyeMap,i.faceUV).rgb;
                    float3 floorRGB = float3(FateEyeFloor(rgb.r,m.r,_FateEyeParams.x),
                        FateEyeFloor(rgb.g,m.r,_FateEyeParams.x), FateEyeFloor(rgb.b,m.r,_FateEyeParams.x));
                    surface = baseColor.rgb * floorRGB + _FateEyeFillColor.rgb * FateEyeFill(m.r,m.b,_FateEyeParams.y);
                    catchlight = FateEyeCatchlight(m.g,_FateEyeParams.z);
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
                // Apply independent artistic lights after the Ramp/detail shading, before fixed eye catchlights.
                // The disabled path skips every operation; outline and face use the same effective key.
                if (_FateArtEnabled > 0.5)
                {
                    float3 n = normalize(i.normalWS);
                    float3 view = GetWorldSpaceNormalizeViewDir(i.positionWS);
                    float3 kc = _FateArtKeyColor.rgb, ec = _FateArtEnvironment.rgb;
                    surface = float3(
                        FateArtTint(surface.r,kc.r,_FateArtKeyColor.w,_FateArtResponse.x,ec.r,_FateArtEnvironment.w,_FateArtResponse.w),
                        FateArtTint(surface.g,kc.g,_FateArtKeyColor.w,_FateArtResponse.x,ec.g,_FateArtEnvironment.w,_FateArtResponse.w),
                        FateArtTint(surface.b,kc.b,_FateArtKeyColor.w,_FateArtResponse.x,ec.b,_FateArtEnvironment.w,_FateArtResponse.w));
                    float fill = FateArtFillWeight(dot(n,_FateArtFillDir.xyz),_FateArtBands.x,_FateArtBands.y,_FateArtFillColor.w,_FateArtResponse.y);
                    float rim = FateArtRimWeight(dot(n,view),dot(n,_FateArtRimDir.xyz),_FateArtBands.z,_FateArtBands.w,_FateArtRimColor.w,_FateArtResponse.z);
                    surface += baseColor.rgb*_FateArtFillColor.rgb*fill + _FateArtRimColor.rgb*rim;
                }
                if (_FateDetailMode > 0.5 && _FateDetailMode < 1.5)
                    surface = lerp(surface,_FateEyeCatchColor.rgb,catchlight);
                return half4(surface, 1);
            }
            ENDHLSL
        }
        // Back-facing expanded hull, explicitly scheduled by AnimeOutlineFeature.
        // Width is measured at vertex projection in render-target pixels, not a
        // promise of exact silhouette thickness for arbitrary mesh topology.
        Pass
        {
            Name "AnimeOutline"
            Tags { "LightMode"="FateAnimeOutline" }
            Cull Front
            ZTest LEqual
            ZWrite Off
            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex OutlineVert
            #pragma fragment OutlineFrag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "FateAnimeMaterial.hlsl"
            #include "FateOutline.hlsl"
            TEXTURE2D(_BaseMap); SAMPLER(sampler_BaseMap);
            struct OutlineAttributes { float4 positionOS:POSITION; float3 normalOS:NORMAL; float2 uv:TEXCOORD0; float4 color:COLOR; };
            struct OutlineVaryings { float4 positionCS:SV_POSITION; float2 uv:TEXCOORD0; float4 ink:TEXCOORD1; };
            OutlineVaryings OutlineVert(OutlineAttributes v)
            {
                OutlineVaryings o;
                float3 n=TransformObjectToWorldNormal(v.normalOS);
                float4 p=TransformObjectToHClip(v.positionOS.xyz);
                float4 d=mul(UNITY_MATRIX_VP,float4(n,0));
                float3 keyDir=_FateArtEnabled>0.5 ? _FateArtKeyDir.xyz : _FateKeyDirectionWS.xyz;
                float key2=dot(keyDir,keyDir);
                float ndl=key2>1e-8 ? dot(n,keyDir*rsqrt(max(key2,1e-8))) : 0;
                float pixels=FateOutlineWidth(_FateOutlineParams.x,_FateOutlineParams.y,ndl,v.color.a,_FateOutlineParams.z);
                float2 size=GetScaledScreenParams().xy;
                float2 offset=FateOutlineOffset(p.x,p.y,p.w,d.x,d.y,d.w,size.x,size.y,pixels);
                // The pass is disabled unless a valid Ramp and outline have been bound.
                float active=(_FateOutlineParams.w>0.5 && _FateRampCount>=1 && _FateRampCount<=8 && dot(offset,offset)>0) ? pixels : 0;
                if(active>0)p.xy+=offset;
                o.positionCS=p; o.uv=TRANSFORM_TEX(v.uv,_BaseMap);
                o.ink=float4(lerp(_FateOutlineShadowColor.rgb,_FateOutlineLitColor.rgb,saturate(ndl*0.5+0.5)),active);
                return o;
            }
            half4 OutlineFrag(OutlineVaryings i):SV_Target
            {
                clip(i.ink.a-0.0001);
                // Match the original cutout rule; texture holes themselves do not gain contours.
                clip(SAMPLE_TEXTURE2D(_BaseMap,sampler_BaseMap,i.uv).a*_BaseColor.a-_Cutoff);
                return half4(i.ink.rgb,1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
