// SPDX-License-Identifier: MPL-2.0
using System;
using System.Collections.Generic;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // All vectors are explicit linear RGB or world-space directions toward a light source.
    // Strength is an artistic multiplier, not Unity light intensity or a physical unit.
    [Serializable] public sealed class AnimeArtLight
    {
        public Vector3 direction = Vector3.forward;
        public Vector3 color = Vector3.one;
        public float strength = 1f;
        public float threshold = 0.5f;
        public float softness = 0.05f;
        public void Validate()
        {
            float m=direction.magnitude;
            if(float.IsNaN(m)||float.IsInfinity(m)||m<1e-6f||m>1e6f||!AnimeDetailBinder.ValidColor(color)||
               !AnimeDetailBinder.InRange(strength,0,4)||!AnimeDetailBinder.InRange(threshold,0,1)||
               !AnimeDetailBinder.InRange(softness,0,0.5f))
                throw new ArgumentException("Invalid artistic light direction, color or band");
        }
    }
    [Serializable] public sealed class AnimeLightingRig
    {
        public AnimeArtLight key=new AnimeArtLight();
        public AnimeArtLight fill=new AnimeArtLight {strength=0};
        public AnimeArtLight rim=new AnimeArtLight {strength=0,threshold=0.7f};
        public Vector3 environmentColor=Vector3.one;
        public float environmentWeight=0;
        public void Validate()
        {
            if(key==null||fill==null||rim==null||!AnimeDetailBinder.ValidColor(environmentColor)||
               !AnimeDetailBinder.InRange(environmentWeight,0,1)) throw new ArgumentException("Invalid light rig");
            key.Validate(); fill.Validate(); rim.Validate();
        }
    }
    [Serializable] public sealed class AnimeLightResponse
    {
        public float key=1,fill=1,rim=1,environment=1;
        public void Validate()
        {
            if(!AnimeDetailBinder.InRange(key,0,1)||!AnimeDetailBinder.InRange(fill,0,1)||
               !AnimeDetailBinder.InRange(rim,0,1)||!AnimeDetailBinder.InRange(environment,0,1))
                throw new ArgumentException("Light response weights must be in [0,1]");
        }
    }
    [Serializable] public sealed class AnimeLightOverride
    {
        public string semantic,region;
        public AnimeLightResponse response;
    }
    // A separate versioned lighting profile composes with the existing ramp profile; no schema break.
    [Serializable] public sealed class AnimeLightingProfile
    {
        public int schemaVersion;
        public string id,track,style;
        public AnimeLightingRig scene,character;
        public AnimeLightResponse defaultResponse;
        public AnimeLightOverride[] materialOverrides;
        public void Validate()
        {
            if(schemaVersion!=1||string.IsNullOrWhiteSpace(id)||track!="NPR_ARTISTIC"||style!="ANIME"||
               scene==null||defaultResponse==null||materialOverrides==null) throw new ArgumentException("Invalid lighting profile");
            scene.Validate(); if(character!=null)character.Validate(); defaultResponse.Validate();
            var keys=new HashSet<string>(StringComparer.Ordinal);
            foreach(var item in materialOverrides)
            {
                if(item==null||item.response==null)throw new ArgumentException("Missing lighting override");
                AnimeRampProfile.ValidateKey(item.semantic,item.region);
                if(!keys.Add(item.semantic+"/"+item.region))throw new ArgumentException("Duplicate lighting override");
                item.response.Validate();
            }
        }
        public static AnimeLightingProfile Parse(string json)
        {
            if(string.IsNullOrWhiteSpace(json))throw new ArgumentException("Lighting profile JSON required");
            var p=JsonUtility.FromJson<AnimeLightingProfile>(json);
            if(p==null)throw new ArgumentException("Invalid lighting JSON");
            p.Validate();return p;
        }
        // Explicit subject selection: character rig overrides scene rig when present; never inferred from asset names.
        public AnimeLightingRig ResolveRig(bool useCharacterRig)
        { Validate();return useCharacterRig&&character!=null?character:scene; }
        public AnimeLightResponse ResolveResponse(string semantic,string region="")
        {
            Validate();AnimeRampProfile.ValidateKey(semantic,region);
            var fallback=defaultResponse;
            foreach(var item in materialOverrides)
            {
                if(item.semantic!=semantic)continue;
                if(item.region==region)return item.response;
                if(item.region=="")fallback=item.response;
            }
            return fallback;
        }
    }
}
