// SPDX-License-Identifier: MPL-2.0
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // Independent opt-in component; multiple components may target different material slots.
    // Do not attach multiple controllers to the same slot. The artistic key direction is
    // inherited from AnimeRampBinder; the URP Renderer Feature is installed once per renderer.
    public sealed class AnimeOutlineBinding : MonoBehaviour
    {
        [SerializeField] private Renderer targetRenderer;
        [SerializeField] private int materialIndex;
        [SerializeField] private AnimeOutlineSettings settings=new AnimeOutlineSettings();
        private Renderer owner;
        private int slot;
        private MaterialPropertyBlock scratch;
        private void OnEnable(){Apply();}
        private void OnDisable(){Clear();}
        private void Clear()
        {
            if(AnimeOutlineBinder.IsValidSlot(owner,slot))AnimeOutlineBinder.Disable(owner,slot,scratch);
            owner=null;
        }
        [ContextMenu("Apply Anime Outline")]
        public void Apply()
        {
            if(settings==null || !AnimeOutlineBinder.IsValidSlot(targetRenderer,materialIndex))
                throw new System.ArgumentException("Assign outline settings and compatible material slot");
            settings.Validate();
            // All validation precedes the mutation; changing slots clears the former owner.
            if(scratch==null)scratch=new MaterialPropertyBlock();
            if(owner!=targetRenderer || slot!=materialIndex)Clear();
            AnimeOutlineBinder.Apply(targetRenderer,materialIndex,settings,scratch);
            owner=targetRenderer;slot=materialIndex;
        }
    }
}
