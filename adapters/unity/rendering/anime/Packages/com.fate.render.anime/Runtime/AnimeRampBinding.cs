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

        private void OnEnable() { Apply(); }

        // 未绑定或配置不合法时抛出明确错误，保留上一次有效属性。
        [ContextMenu("Apply Anime Ramp")]
        public void Apply()
        {
            if (targetRenderer == null) throw new System.InvalidOperationException("Assign target Renderer");
            if (profileJson == null) throw new System.InvalidOperationException("Assign Anime profile TextAsset");
            AnimeRampBinder.Apply(targetRenderer,materialIndex,AnimeRampProfile.Parse(profileJson.text),semantic,region,keyDirectionWS);
        }
    }
}
