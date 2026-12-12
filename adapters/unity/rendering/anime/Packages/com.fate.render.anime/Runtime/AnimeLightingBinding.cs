// SPDX-License-Identifier: MPL-2.0
using UnityEngine;
namespace Fate.Rendering.Anime
{
    // Explicit, per-slot lighting selection. Host calls Apply on rig/semantic changes, not every frame.
    // Use only one lighting controller per slot. The Ramp binding remains separately owned.
    public sealed class AnimeLightingBinding : MonoBehaviour
    {
        [SerializeField] private Renderer targetRenderer;
        [SerializeField] private int materialIndex;
        [SerializeField] private TextAsset lightingProfile;
        [SerializeField] private bool useCharacterRig=true;
        [SerializeField] private string semantic="Generic",region="";
        private Renderer owner;
        private int slot;
        private MaterialPropertyBlock scratch;
        private void OnEnable(){Apply();}
        private void OnDisable(){Clear();}
        private void Clear()
        {
            if(AnimeOutlineBinder.IsValidSlot(owner,slot))AnimeLightingBinder.Disable(owner,slot,scratch);
            owner=null;
        }
        [ContextMenu("Apply Anime Lighting")]
        public void Apply()
        {
            if(lightingProfile==null||!AnimeOutlineBinder.IsValidSlot(targetRenderer,materialIndex))
                throw new System.ArgumentException("Assign lighting profile and compatible slot");
            var p=AnimeLightingProfile.Parse(lightingProfile.text);
            p.ResolveResponse(semantic,region);
            if(scratch==null)scratch=new MaterialPropertyBlock();
            if(owner!=targetRenderer||slot!=materialIndex)Clear();
            AnimeLightingBinder.Apply(targetRenderer,materialIndex,p,useCharacterRig,semantic,region,scratch);
            owner=targetRenderer;slot=materialIndex;
        }
    }
}
