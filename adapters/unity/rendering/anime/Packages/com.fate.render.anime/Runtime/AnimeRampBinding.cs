// SPDX-License-Identifier: MPL-2.0
using UnityEngine;

namespace Fate.Rendering.Anime
{
    // Inspector 入口：显式选择语义、材质槽和艺术主光；不影响逻辑资产或物理状态。
    // 运行时更新由宿主调用 Apply，避免每帧解析配置或创建属性块。
    [DisallowMultipleComponent]
    public sealed class AnimeRampBinding : MonoBehaviour
    {
        [SerializeField] private Renderer targetRenderer;
        [SerializeField] private int materialIndex;
        [SerializeField] private TextAsset profileJson;
        [SerializeField] private string semantic = "Generic";
        [SerializeField] private string region = "";
        [SerializeField] private Vector3 keyDirectionWS = new Vector3(-0.55f,0.6f,1f);

        [SerializeField] private bool useFaceThreshold;
        [SerializeField] private Transform head;
        [SerializeField] private AnimeFaceSettings faceSettings = new AnimeFaceSettings();
        private Renderer faceOwner;
        private int faceSlot;
        private MaterialPropertyBlock scratch;
        private Transform boundHead;
        private AnimeFaceSettings boundSettings;
        private Quaternion lastHeadRotation;

        private void OnEnable() { Apply(); }
        private void LateUpdate()
        {
            // Bone rotation follows animation; no JSON parse or profile-array allocation here.
            if (faceOwner == null) return;
            if (boundHead == null || boundSettings.thresholdMap == null) { ClearFace(); return; }
            if (boundHead.rotation != lastHeadRotation)
            {
                AnimeFaceBinder.Apply(faceOwner,faceSlot,boundHead,boundSettings,scratch);
                lastHeadRotation=boundHead.rotation;
            }
        }
        private void OnDisable() { ClearFace(); }
        private void ClearFace()
        {
            if (faceOwner != null)
            {
                // The owner may have been destroyed or its material slots replaced by the host.
                var slots=faceOwner.sharedMaterials;
                if (faceSlot>=0 && faceSlot<slots.Length && slots[faceSlot]!=null && slots[faceSlot].shader!=null &&
                    slots[faceSlot].shader.name=="Fate/Anime/ProgrammableCel") AnimeFaceBinder.Disable(faceOwner,faceSlot,scratch);
            }
            faceOwner=null; boundHead=null; boundSettings=null;
        }

        // 未绑定或配置不合法时抛出明确错误，保留上一次有效属性。
        [ContextMenu("Apply Anime Ramp")]
        public void Apply()
        {
            if (targetRenderer == null) throw new System.InvalidOperationException("Assign target Renderer");
            if (profileJson == null) throw new System.InvalidOperationException("Assign Anime profile TextAsset");
            // Validate face settings before changing any existing rendering state.
            if (useFaceThreshold)
            {
                if (semantic!="Skin" || region!="Face" || head==null || faceSettings==null)
                    throw new System.ArgumentException("Face threshold requires Skin/Face and a head transform");
                faceSettings.Validate();
            }
            AnimeRampBinder.Apply(targetRenderer,materialIndex,AnimeRampProfile.Parse(profileJson.text),semantic,region,keyDirectionWS);
            ClearFace();
            if (scratch==null) scratch=new MaterialPropertyBlock();
            if (useFaceThreshold)
            {
                AnimeFaceBinder.Apply(targetRenderer,materialIndex,head,faceSettings,scratch);
                faceOwner=targetRenderer; faceSlot=materialIndex; boundHead=head; lastHeadRotation=head.rotation;
                boundSettings=new AnimeFaceSettings { thresholdMap=faceSettings.thresholdMap, softness=faceSettings.softness,
                    seamWidth=faceSettings.seamWidth, shadowCoordinate=faceSettings.shadowCoordinate, litCoordinate=faceSettings.litCoordinate };
            }
        }
    }
}
