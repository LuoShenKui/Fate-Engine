// SPDX-License-Identifier: MPL-2.0
using System;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    [Serializable] public sealed class AnimeOutlineSettings
    {
        [Range(0,16)] public float shadowPixels=3f;
        [Range(0,16)] public float litPixels=1.5f;
        public Vector3 shadowColor=new Vector3(0.035f,0.018f,0.055f);
        public Vector3 litColor=new Vector3(0.12f,0.06f,0.15f);
        public bool useVertexAlpha;
        // Colors are linear RGB, not inspector sRGB values.
        public void Validate()
        {
            if(!AnimeDetailBinder.InRange(shadowPixels,0,16) || !AnimeDetailBinder.InRange(litPixels,0,16) ||
                !AnimeDetailBinder.ValidColor(shadowColor) || !AnimeDetailBinder.ValidColor(litColor))
                throw new ArgumentException("Invalid outline pixel widths or linear RGB colors");
        }
    }
    // One property block per renderer/material slot. Does not replace shared materials,
    // mesh geometry, ramp configuration or Face/Eye/Hair specialization.
    public static class AnimeOutlineBinder
    {
        private static readonly int Params=Shader.PropertyToID("_FateOutlineParams");
        private static readonly int Shadow=Shader.PropertyToID("_FateOutlineShadowColor");
        private static readonly int Lit=Shader.PropertyToID("_FateOutlineLitColor");
        internal static bool IsValidSlot(Renderer r,int slot)
        {
            if(r==null)return false;
            var m=r.sharedMaterials;
            return slot>=0 && slot<m.Length && m[slot]!=null && m[slot].shader!=null && m[slot].shader.name=="Fate/Anime/ProgrammableCel";
        }
        private static void RequireSlot(Renderer r,int slot)
        {
            if(!IsValidSlot(r,slot))throw new ArgumentException("Outline slot must use Fate/Anime/ProgrammableCel");
        }
        public static void Apply(Renderer renderer,int slot,AnimeOutlineSettings settings,MaterialPropertyBlock scratch=null)
        {
            RequireSlot(renderer,slot);
            if(settings==null)throw new ArgumentNullException(nameof(settings));
            settings.Validate();
            var b=scratch??new MaterialPropertyBlock(); renderer.GetPropertyBlock(b,slot);
            b.SetVector(Params,new Vector4(settings.shadowPixels,settings.litPixels,settings.useVertexAlpha?1f:0f,1f));
            b.SetVector(Shadow,new Vector4(settings.shadowColor.x,settings.shadowColor.y,settings.shadowColor.z,0));
            b.SetVector(Lit,new Vector4(settings.litColor.x,settings.litColor.y,settings.litColor.z,0));
            renderer.SetPropertyBlock(b,slot);
        }
        public static void Disable(Renderer renderer,int slot,MaterialPropertyBlock scratch=null)
        {
            RequireSlot(renderer,slot);
            var b=scratch??new MaterialPropertyBlock(); renderer.GetPropertyBlock(b,slot);
            b.SetVector(Params,Vector4.zero); renderer.SetPropertyBlock(b,slot);
        }
    }
}
