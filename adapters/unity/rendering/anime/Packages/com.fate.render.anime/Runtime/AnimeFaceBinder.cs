// SPDX-License-Identifier: MPL-2.0
using System;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // Face shading is an opt-in visual interpretation of Skin/Face, never physics geometry.
    [Serializable] public sealed class AnimeFaceSettings
    {
        public Texture2D thresholdMap;
        [Range(0,0.5f)] public float softness=0.02f;
        [Range(0.001f,1)] public float seamWidth=0.08f;
        [Range(0,1)] public float shadowCoordinate=0.25f;
        [Range(0,1)] public float litCoordinate=0.85f;
        private static bool InRange(float x,float min,float max) => !float.IsNaN(x) && x>=min && x<=max;
        public void Validate()
        {
            if (thresholdMap==null || !InRange(softness,0,0.5f) || !InRange(seamWidth,0.001f,1) ||
                !InRange(shadowCoordinate,0,1) || !InRange(litCoordinate,0,1) || shadowCoordinate>=litCoordinate)
                throw new ArgumentException("Invalid face threshold map, softness, seam or coordinates");
        }
    }
    public static class AnimeFaceBinder
    {
        private static readonly int Enabled=Shader.PropertyToID("_FateFaceEnabled");
        private static readonly int Map=Shader.PropertyToID("_FateFaceMap");
        private static readonly int Forward=Shader.PropertyToID("_FateFaceForwardWS");
        private static readonly int Right=Shader.PropertyToID("_FateFaceRightWS");
        private static readonly int Params=Shader.PropertyToID("_FateFaceParams");
        private static void ValidateSlot(Renderer renderer,int slot)
        {
            if(renderer==null) throw new ArgumentNullException(nameof(renderer));
            var materials=renderer.sharedMaterials;
            if(slot<0 || slot>=materials.Length) throw new ArgumentOutOfRangeException(nameof(slot));
            if(materials[slot]==null || materials[slot].shader==null || materials[slot].shader.name!="Fate/Anime/ProgrammableCel")
                throw new ArgumentException("Face slot must use Fate/Anime/ProgrammableCel");
        }
        // Reuse a property block supplied by a component; preserve the other ramp fields.
        // Quaternion rotation (not lossy scale) supplies a stable head-local orthonormal basis.
        public static void Apply(Renderer renderer,int slot,Transform head,AnimeFaceSettings settings,
                                 MaterialPropertyBlock scratch=null)
        {
            ValidateSlot(renderer,slot);
            if(head==null || settings==null) throw new ArgumentNullException();
            settings.Validate();
            var forward=head.rotation*Vector3.forward; var right=head.rotation*Vector3.right;
            var b=scratch ?? new MaterialPropertyBlock();
            renderer.GetPropertyBlock(b,slot);
            b.SetTexture(Map,settings.thresholdMap);
            b.SetVector(Forward,new Vector4(forward.x,forward.y,forward.z,0));
            b.SetVector(Right,new Vector4(right.x,right.y,right.z,0));
            b.SetVector(Params,new Vector4(settings.softness,settings.seamWidth,settings.shadowCoordinate,settings.litCoordinate));
            b.SetFloat("_FateDetailMode",0);
            b.SetFloat(Enabled,1);
            renderer.SetPropertyBlock(b,slot);
        }
        // Only disable the face branch; leave the existing ramp and other caller properties intact.
        public static void Disable(Renderer renderer,int slot,MaterialPropertyBlock scratch=null)
        {
            ValidateSlot(renderer,slot);
            var b=scratch ?? new MaterialPropertyBlock();
            renderer.GetPropertyBlock(b,slot); b.SetFloat(Enabled,0); renderer.SetPropertyBlock(b,slot);
        }
    }
}
