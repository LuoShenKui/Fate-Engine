// SPDX-License-Identifier: MPL-2.0
#ifndef FATE_ANIME_RAMP_INCLUDED
#define FATE_ANIME_RAMP_INCLUDED

// 输入 d 为 [0,1] 的艺术化光照坐标，derivative 由片元阶段传入。
// 八个颜色槽、七个阈值槽固定，配置色阶数量不会改变 Shader 结构。
// 按由暗到亮顺序混合，与实验版 v0.2 CPU/GLSL 参考算法相同。
float3 FateSampleRamp(float d, float derivative, int count, float4 colors[8],
                      float edges[7], float widths[7], float antialias)
{
    float3 rgb = float3(colors[0].x, colors[0].y, colors[0].z);
    float aa = derivative * 0.75f * antialias;
    for (int i = 0; i < 7; ++i)
    {
        if (i + 1 < count)
        {
            float edge = edges[i];
            float w = max(widths[i], aa);
            // 零宽度走硬色阶，避免 smoothstep 同端点。
            float t = w > 0.0f ? saturate((d - edge + w) / (2.0f * w)) : (d >= edge ? 1.0f : 0.0f);
            if (w > 0.0f) t = t * t * (3.0f - 2.0f * t);
            rgb = lerp(rgb, float3(colors[i+1].x, colors[i+1].y, colors[i+1].z), t);
        }
    }
    return rgb;
}
#endif
