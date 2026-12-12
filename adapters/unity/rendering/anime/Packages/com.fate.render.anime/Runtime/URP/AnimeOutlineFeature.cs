// SPDX-License-Identifier: MPL-2.0
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
#if FATE_URP17_RENDER_GRAPH
using UnityEngine.Rendering.RenderGraphModule;
#endif

namespace Fate.Rendering.Anime
{
    // URP 14 compatibility and URP 17 Render Graph host adapter. The custom LightMode is not drawn by the ordinary opaque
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
#if !UNITY_6000_3_OR_NEWER
        // URP 14 exposes target handles only after allocation, not in AddRenderPasses.
        public override void SetupRenderPasses(ScriptableRenderer renderer,in RenderingData renderingData)
        {
            if(pass!=null && Supports(renderingData))pass.SetTargets(renderer.cameraColorTargetHandle,renderer.cameraDepthTargetHandle);
        }
#endif
        private sealed class OutlinePass : ScriptableRenderPass
        {
            private static readonly ShaderTagId Tag=new ShaderTagId("FateAnimeOutline");
            private FilteringSettings filter;
#if !UNITY_6000_3_OR_NEWER
            private RTHandle color,depth;
#endif
            public OutlinePass(){renderPassEvent=RenderPassEvent.AfterRenderingOpaques;}
            public void SetLayers(LayerMask mask){filter=new FilteringSettings(RenderQueueRange.opaque,mask.value);}
#if !UNITY_6000_3_OR_NEWER
            public void SetTargets(RTHandle c,RTHandle d){color=c;depth=d;}
            public override void OnCameraSetup(CommandBuffer cmd,ref RenderingData renderingData){ConfigureTarget(color,depth);ConfigureClear(ClearFlag.None,Color.clear);}
#endif
#if FATE_URP17_RENDER_GRAPH
            private sealed class GraphPassData
            {
                internal RendererListHandle outlines;
            }

            public override void RecordRenderGraph(RenderGraph graph, ContextContainer frame)
            {
                var resources = frame.Get<UniversalResourceData>();
                if (!resources.activeColorTexture.IsValid() || !resources.activeDepthTexture.IsValid())
                    return;

                var rendering = frame.Get<UniversalRenderingData>();
                var camera = frame.Get<UniversalCameraData>();
                var lights = frame.Get<UniversalLightData>();
                var drawing = RenderingUtils.CreateDrawingSettings(Tag, rendering, camera, lights,
                    camera.defaultOpaqueSortFlags);
                var parameters = new RendererListParams(rendering.cullResults, drawing, filter);

                using (var builder = graph.AddRasterRenderPass<GraphPassData>("Fate Anime Outline", out var data))
                {
                    data.outlines = graph.CreateRendererList(parameters);
                    builder.UseRendererList(data.outlines);
                    // Load opaque color; the hull only writes pixels that survive the opaque depth test.
                    // ZWrite Off in AnimeOutline keeps depth/occlusion identical for subsequent passes.
                    builder.SetRenderAttachment(resources.activeColorTexture, 0, AccessFlags.ReadWrite);
                    builder.SetRenderAttachmentDepth(resources.activeDepthTexture, AccessFlags.Read);
                    builder.SetRenderFunc(static (GraphPassData pass, RasterGraphContext context) =>
                        context.cmd.DrawRendererList(pass.outlines));
                }
            }
#endif
#if !UNITY_6000_3_OR_NEWER
            public override void Execute(ScriptableRenderContext context,ref RenderingData renderingData)
            {
                // Use existing culling and original material/MPB. Never override the material
                // or read PBR final shading. The shader depth-tests against opaque surfaces.
                var drawing=CreateDrawingSettings(Tag,ref renderingData,SortingCriteria.CommonOpaque);
                context.DrawRenderers(renderingData.cullResults,ref drawing,ref filter);
            }
#endif
        }
    }
}
