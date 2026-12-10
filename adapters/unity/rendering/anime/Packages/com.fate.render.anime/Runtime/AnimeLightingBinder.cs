// SPDX-License-Identifier: MPL-2.0
using System;
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // Only writes lighting-owned properties; the original Ramp key is never overwritten.
    // Independent controllers for face/detail/outline may safely share this material slot.
    public static class AnimeLightingBinder
    {
        private static Vector4 V(Vector3 v,float w=0)=>new Vector4(v.x,v.y,v.z,w);
        private static void RequireSlot(Renderer r,int slot)
        {
            if(!AnimeOutlineBinder.IsValidSlot(r,slot))throw new ArgumentException("Lighting slot must use Fate/Anime/ProgrammableCel");
        }
        public static void Apply(Renderer r,int slot,AnimeLightingProfile profile,bool character,string semantic,string region="",MaterialPropertyBlock scratch=null)
        {
            RequireSlot(r,slot);
            if(profile==null)throw new ArgumentNullException(nameof(profile));
            // Resolve and validate all inputs before touching renderer state.
            var rig=profile.ResolveRig(character);var response=profile.ResolveResponse(semantic,region);
            var b=scratch??new MaterialPropertyBlock();r.GetPropertyBlock(b,slot);
            b.SetVector("_FateArtKeyDir",V(rig.key.direction/rig.key.direction.magnitude));
            b.SetVector("_FateArtKeyColor",V(rig.key.color,rig.key.strength));
            b.SetVector("_FateArtFillDir",V(rig.fill.direction/rig.fill.direction.magnitude));
            b.SetVector("_FateArtFillColor",V(rig.fill.color,rig.fill.strength));
            b.SetVector("_FateArtRimDir",V(rig.rim.direction/rig.rim.direction.magnitude));
            b.SetVector("_FateArtRimColor",V(rig.rim.color,rig.rim.strength));
            b.SetVector("_FateArtBands",new Vector4(rig.fill.threshold,rig.fill.softness,rig.rim.threshold,rig.rim.softness));
            b.SetVector("_FateArtEnvironment",V(rig.environmentColor,rig.environmentWeight));
            b.SetVector("_FateArtResponse",new Vector4(response.key,response.fill,response.rim,response.environment));
            b.SetFloat("_FateArtEnabled",1);
            r.SetPropertyBlock(b,slot);
        }
        // No destructive clear: disabling restores legacy direction and bypasses all artistic operations.
        public static void Disable(Renderer r,int slot,MaterialPropertyBlock scratch=null)
        {
            RequireSlot(r,slot);var b=scratch??new MaterialPropertyBlock();r.GetPropertyBlock(b,slot);
            b.SetFloat("_FateArtEnabled",0);r.SetPropertyBlock(b,slot);
        }
    }
}
