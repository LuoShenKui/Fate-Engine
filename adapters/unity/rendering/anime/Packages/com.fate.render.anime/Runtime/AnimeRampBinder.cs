// SPDX-License-Identifier: MPL-2.0
using System;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // 只修改宿主的渲染属性；不改共享 Material、骨骼、碰撞或 World Kernel。
    public static class AnimeRampBinder
    {
        private static readonly int Count = Shader.PropertyToID("_FateRampCount");
        private static readonly int Colors = Shader.PropertyToID("_FateRampColors");
        private static readonly int Edges = Shader.PropertyToID("_FateRampEdges");
        private static readonly int Soft = Shader.PropertyToID("_FateRampSoft");
        private static readonly int AA = Shader.PropertyToID("_FateRampAA");
        private static readonly int KeyDirection = Shader.PropertyToID("_FateKeyDirectionWS");

        // 调用方从视觉语义层传入艺术主光方向（世界空间、表面指向光源）。
        // 每个 renderer/material slot 独立；固定数组容量避免 Unity 首次设置后的长度问题。
        public static void Apply(Renderer renderer, int materialIndex, AnimeRampProfile profile,
                                 string semantic, string region, Vector3 keyDirectionWS)
        {
            if (renderer == null || profile == null) throw new ArgumentNullException();
            var materials = renderer.sharedMaterials;
            if (materialIndex < 0 || materialIndex >= materials.Length) throw new ArgumentOutOfRangeException(nameof(materialIndex));
            var material = materials[materialIndex];
            if (material == null || material.shader == null || material.shader.name != "Fate/Anime/ProgrammableCel")
                throw new ArgumentException("The slot must use Fate/Anime/ProgrammableCel");
            float magnitude = keyDirectionWS.magnitude;
            if (float.IsNaN(magnitude) || float.IsInfinity(magnitude) || magnitude < 1e-6f)
                throw new ArgumentException("Artistic key direction must be finite and nonzero");
            var ramp = profile.Resolve(semantic,region);
            var colors = new Vector4[8]; var edges = new float[7]; var widths = new float[7];
            for (int i = 0; i < ramp.colors.Length; ++i)
            {
                var c = ramp.colors[i]; colors[i] = new Vector4(c.r,c.g,c.b,0);
            }
            Array.Copy(ramp.thresholds,edges,ramp.thresholds.Length);
            Array.Copy(ramp.softness,widths,ramp.softness.Length);
            // 保留调用方的同槽位 property block；不承诺 SRP Batcher 优化。
            var block = new MaterialPropertyBlock();
            renderer.GetPropertyBlock(block,materialIndex);
            // Switching semantic must never carry a stale feature into a different material role.
            if (semantic!="Skin" || region!="Face") block.SetFloat("_FateFaceEnabled",0);
            float detail=block.GetFloat("_FateDetailMode");
            if ((detail==1 && semantic!="Eye") || (detail==2 && semantic!="Hair")) block.SetFloat("_FateDetailMode",0);
            block.SetFloat(Count,ramp.colors.Length);
            block.SetVectorArray(Colors,colors);
            block.SetFloatArray(Edges,edges);
            block.SetFloatArray(Soft,widths);
            block.SetFloat(AA,ramp.antialias ? 1f : 0f);
            var direction = keyDirectionWS / magnitude;
            block.SetVector(KeyDirection,new Vector4(direction.x,direction.y,direction.z,0));
            renderer.SetPropertyBlock(block,materialIndex);
        }
    }
}
