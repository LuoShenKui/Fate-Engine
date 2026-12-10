// SPDX-License-Identifier: MPL-2.0
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

namespace Fate.Rendering.Anime
{
    // URP 14 host adapter. The custom LightMode is not drawn by the ordinary opaque
    // pass; this feature schedules it explicitly after opaque color/depth is available.
    public sealed class AnimeOutlineFeature : ScriptableRendererFeature
    {
        [SerializeField] private LayerMask layers=~0;
        private OutlinePass pass;
        public override void Create(){pass=new OutlinePass();}
        private static bool Supports(in RenderingData data)
        {
            var c=data.cameraData;
            // No implicit overlay-camera redraw; XR and camera stacks are not validated.
            return c.renderType==CameraRenderType.Base && !c.camera.stereoEnabled &&
                (c.cameraType==CameraType.Game || c.cameraType==CameraType.SceneView);
        }
        public override void AddRenderPasses(ScriptableRenderer renderer,ref RenderingData renderingData)
        {
            if(pass==null || !Supports(renderingData))return;
            pass.SetLayers(layers); renderer.EnqueuePass(pass);
        }
        // URP 14 exposes target handles only after allocation, not in AddRenderPasses.
        public override void SetupRenderPasses(ScriptableRenderer renderer,in RenderingData renderingData)
        {
            if(pass!=null && Supports(renderingData))pass.SetTargets(renderer.cameraColorTargetHandle,renderer.cameraDepthTargetHandle);
        }
        private sealed class OutlinePass : ScriptableRenderPass
        {
            private static readonly ShaderTagId Tag=new ShaderTagId("FateAnimeOutline");
            private FilteringSettings filter;
            private RTHandle color,depth;
            public OutlinePass(){renderPassEvent=RenderPassEvent.AfterRenderingOpaques;}
            public void SetLayers(LayerMask mask){filter=new FilteringSettings(RenderQueueRange.opaque,mask.value);}
            public void SetTargets(RTHandle c,RTHandle d){color=c;depth=d;}
            public override void OnCameraSetup(CommandBuffer cmd,ref RenderingData renderingData){ConfigureTarget(color,depth);ConfigureClear(ClearFlag.None,Color.clear);}
            public override void Execute(ScriptableRenderContext context,ref RenderingData renderingData)
            {
                // Use existing culling and original material/MPB. Never override the material
                // or read PBR final shading. The shader depth-tests against opaque surfaces.
                var drawing=CreateDrawingSettings(Tag,ref renderingData,SortingCriteria.CommonOpaque);
                context.DrawRenderers(renderingData.cullResults,ref drawing,ref filter);
            }
        }
    }
}
