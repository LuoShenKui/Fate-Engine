// SPDX-License-Identifier: MPL-2.0
using System;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // RGB values are explicit linear multipliers; the texture is a linear data map.
    [Serializable] public sealed class AnimeEyeSettings
    {
        public Texture2D mask;
        [Range(0,1)] public float irisFloor=0.65f;
        [Range(0,4)] public float fillStrength=0.3f;
        [Range(0,1)] public float catchlightStrength=1f;
        public Vector3 fillColor=new Vector3(0.15f,0.55f,1f);
        public Vector3 catchlightColor=Vector3.one;
        public void Validate()
        {
            if(mask==null || !AnimeDetailBinder.InRange(irisFloor,0,1) ||
                !AnimeDetailBinder.InRange(fillStrength,0,4) || !AnimeDetailBinder.InRange(catchlightStrength,0,1) ||
                !AnimeDetailBinder.ValidColor(fillColor) || !AnimeDetailBinder.ValidColor(catchlightColor))
                throw new ArgumentException("Invalid eye data map, colors or strengths");
        }
    }
    [Serializable] public sealed class AnimeHairBand
    {
        [Range(-1,1)] public float center;
        [Range(0.001f,1)] public float width=0.1f;
        [Range(0,0.5f)] public float softness=0.02f;
        [Range(0,4)] public float strength=0.5f;
        public Vector3 color=Vector3.one;
        public void Validate()
        {
            if(!AnimeDetailBinder.InRange(center,-1,1) || !AnimeDetailBinder.InRange(width,0.001f,1) ||
                !AnimeDetailBinder.InRange(softness,0,0.5f) || !AnimeDetailBinder.InRange(strength,0,4) ||
                !AnimeDetailBinder.ValidColor(color)) throw new ArgumentException("Invalid hair highlight band");
        }
        internal Vector4 Parameters => new Vector4(center,width,softness,strength);
    }
    [Serializable] public sealed class AnimeHairSettings
    {
        public Texture2D flowMask;
        public AnimeHairBand primary=new AnimeHairBand();
        public AnimeHairBand secondary=new AnimeHairBand {center=0.35f,width=0.055f,strength=0.25f};
        public void Validate()
        {
            if(flowMask==null || primary==null || secondary==null) throw new ArgumentException("Hair map and both bands are required");
            primary.Validate(); secondary.Validate();
        }
    }
    // All changes are scoped to a material slot; validate before modifying the block.
    // Host explicitly calls Eye/Hair for the matching semantic. A single slot cannot combine Face/Eye/Hair.
    public static class AnimeDetailBinder
    {
        internal static bool InRange(float x,float min,float max) => !float.IsNaN(x) && x>=min && x<=max;
        internal static bool ValidColor(Vector3 c) => InRange(c.x,0,4)&&InRange(c.y,0,4)&&InRange(c.z,0,4);
        private static Vector4 V(Vector3 c) => new Vector4(c.x,c.y,c.z,0);
        private static readonly int Mode=Shader.PropertyToID("_FateDetailMode");
        private static readonly int Face=Shader.PropertyToID("_FateFaceEnabled");
        private static readonly int EyeMap=Shader.PropertyToID("_FateEyeMap");
        private static readonly int EyeParams=Shader.PropertyToID("_FateEyeParams");
        private static readonly int EyeFill=Shader.PropertyToID("_FateEyeFillColor");
        private static readonly int EyeCatch=Shader.PropertyToID("_FateEyeCatchColor");
        private static readonly int HairMap=Shader.PropertyToID("_FateHairMap");
        private static readonly int HairA=Shader.PropertyToID("_FateHairBandA");
        private static readonly int HairB=Shader.PropertyToID("_FateHairBandB");
        private static readonly int HairColorA=Shader.PropertyToID("_FateHairColorA");
        private static readonly int HairColorB=Shader.PropertyToID("_FateHairColorB");
        private static void ValidateSlot(Renderer renderer,int slot)
        {
            if(renderer==null) throw new ArgumentNullException(nameof(renderer));
            var materials=renderer.sharedMaterials;
            if(slot<0 || slot>=materials.Length) throw new ArgumentOutOfRangeException(nameof(slot));
            if(materials[slot]==null || materials[slot].shader==null || materials[slot].shader.name!="Fate/Anime/ProgrammableCel")
                throw new ArgumentException("Detail slot must use Fate/Anime/ProgrammableCel");
        }
        public static void ApplyEye(Renderer renderer,int slot,AnimeEyeSettings settings,MaterialPropertyBlock scratch=null)
        {
            ValidateSlot(renderer,slot);
            if(settings==null) throw new ArgumentNullException(nameof(settings));
            settings.Validate();
            var b=scratch??new MaterialPropertyBlock(); renderer.GetPropertyBlock(b,slot);
            b.SetTexture(EyeMap,settings.mask);
            b.SetVector(EyeParams,new Vector4(settings.irisFloor,settings.fillStrength,settings.catchlightStrength,0));
            b.SetVector(EyeFill,V(settings.fillColor)); b.SetVector(EyeCatch,V(settings.catchlightColor));
            b.SetFloat(Face,0); b.SetFloat(Mode,1); renderer.SetPropertyBlock(b,slot);
        }
        public static void ApplyHair(Renderer renderer,int slot,AnimeHairSettings settings,MaterialPropertyBlock scratch=null)
        {
            ValidateSlot(renderer,slot);
            if(settings==null) throw new ArgumentNullException(nameof(settings));
            settings.Validate();
            var b=scratch??new MaterialPropertyBlock(); renderer.GetPropertyBlock(b,slot);
            b.SetTexture(HairMap,settings.flowMask);
            b.SetVector(HairA,settings.primary.Parameters); b.SetVector(HairB,settings.secondary.Parameters);
            b.SetVector(HairColorA,V(settings.primary.color)); b.SetVector(HairColorB,V(settings.secondary.color));
            b.SetFloat(Face,0); b.SetFloat(Mode,2); renderer.SetPropertyBlock(b,slot);
        }
        public static void Disable(Renderer renderer,int slot,MaterialPropertyBlock scratch=null)
        {
            ValidateSlot(renderer,slot);
            var b=scratch??new MaterialPropertyBlock(); renderer.GetPropertyBlock(b,slot);
            b.SetFloat(Mode,0); renderer.SetPropertyBlock(b,slot);
        }
    }
}
