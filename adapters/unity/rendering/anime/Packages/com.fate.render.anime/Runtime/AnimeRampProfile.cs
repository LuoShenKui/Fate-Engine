// SPDX-License-Identifier: MPL-2.0
using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // JsonUtility 不支持嵌套数组，因此用命名 RGB 分量表达线性倍率。
    [Serializable] public sealed class RampColor { public float r, g, b; }
    [Serializable] public sealed class RampDefinition
    {
        public RampColor[] colors;
        public float[] thresholds, softness;
        public bool antialias;
    }
    [Serializable] public sealed class RampOverride
    {
        public string semantic, region;
        public RampDefinition ramp;
    }
    [Serializable] public sealed class AnimeRampProfile
    {
        public int schemaVersion;
        public string id, version, track, style;
        public RampDefinition defaultRamp;
        public RampOverride[] materialOverrides;

        private static readonly HashSet<string> Semantics = new HashSet<string>(StringComparer.Ordinal)
        { "Skin", "Hair", "Eye", "Cloth", "Metal", "Wood", "Stone", "Glass", "Water", "Vegetation", "Generic" };

        // 拒绝非有限值；跨字段约束由 JSON Schema 之外的语义校验完成。
        private static bool InRange(float x, float min, float max) => !float.IsNaN(x) && !float.IsInfinity(x) && x >= min && x <= max;
        public static void ValidateKey(string semantic, string region)
        {
            if (!Semantics.Contains(semantic)) throw new ArgumentException("Unknown semantic: " + semantic);
            if (region == "") return;
            if (region == "Face" && semantic == "Skin") return;
            if (region == "Line" && semantic == "Generic") return;
            if (region == "Accessory") return;
            if (region != null && region.Length <= 31 && Regex.IsMatch(region,@"\AArtist\.[A-Za-z][A-Za-z0-9_-]{0,23}\z")) return;
            throw new ArgumentException("Invalid semantic/region pair: " + semantic + "/" + region);
        }
        public static void ValidateRamp(RampDefinition ramp)
        {
            if (ramp == null || ramp.colors == null || ramp.colors.Length < 1 || ramp.colors.Length > 8)
                throw new ArgumentException("Expected 1–8 ramp colors");
            int n = ramp.colors.Length - 1;
            if (ramp.thresholds == null || ramp.softness == null || ramp.thresholds.Length != n || ramp.softness.Length != n)
                throw new ArgumentException("Expected N-1 thresholds and widths");
            foreach (var c in ramp.colors)
                if (c == null || !InRange(c.r,0,4) || !InRange(c.g,0,4) || !InRange(c.b,0,4))
                    throw new ArgumentException("Invalid linear RGB multiplier");
            for (int i = 0; i < n; ++i)
            {
                float x = ramp.thresholds[i];
                if (!(x > 0 && x < 1) || (i > 0 && x <= ramp.thresholds[i-1]) || !InRange(ramp.softness[i],0,0.5f))
                    throw new ArgumentException("Invalid threshold order or softness");
            }
        }
        public void Validate()
        {
            if (schemaVersion != 1 || track != "NPR_ARTISTIC" || style != "ANIME" ||
                id == null || !Regex.IsMatch(id,@"\A[a-z0-9][a-z0-9._-]*\z") ||
                version == null || !Regex.IsMatch(version,@"\A[0-9]+\.[0-9]+\.[0-9]+\z"))
                throw new ArgumentException("Unsupported Anime profile identity/track/schema");
            ValidateRamp(defaultRamp);
            if (materialOverrides == null) throw new ArgumentException("materialOverrides is required");
            var keys = new HashSet<string>(StringComparer.Ordinal);
            foreach (var entry in materialOverrides)
            {
                if (entry == null) throw new ArgumentException("Null override");
                ValidateKey(entry.semantic,entry.region);
                if (!keys.Add(entry.semantic + "/" + entry.region)) throw new ArgumentException("Duplicate semantic override");
                ValidateRamp(entry.ramp);
            }
        }
        // JsonUtility 负责解析，完整 JSON Schema 校验在导入工具中进行；此处负责语义校验。
        public static AnimeRampProfile Parse(string json)
        {
            if (string.IsNullOrWhiteSpace(json)) throw new ArgumentException("Profile JSON is required");
            var profile = JsonUtility.FromJson<AnimeRampProfile>(json);
            if (profile == null) throw new ArgumentException("Invalid profile JSON");
            profile.Validate();
            return profile;
        }
        // 确切语义+区域 > 同语义默认区域 > 全局色带。没有材质名推断。
        public RampDefinition Resolve(string semantic, string region = "")
        {
            Validate(); ValidateKey(semantic,region);
            RampDefinition fallback = defaultRamp;
            foreach (var item in materialOverrides)
            {
                if (item.semantic != semantic) continue;
                if (item.region == region) return item.ramp;
                if (item.region == "") fallback = item.ramp;
            }
            return fallback;
        }
    }
}
