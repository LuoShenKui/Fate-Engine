// SPDX-License-Identifier: MPL-2.0
// Copied into the disposable Unity 6 test project only.
using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Text;
using Fate.Rendering.Anime;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

public static class FateNprHostCapture
{
    [Serializable] private sealed class Pair
    {
        public string id;
        public int width, height, changedPixels, repeatDeltaPixels;
    }

    [Serializable] private sealed class Report
    {
        public string unityVersion, api, device, mode, colorSpace;
        public bool complete;
        public List<Pair> pairs = new List<Pair>();
    }

    private static string Argument(string key)
    {
        var args = Environment.GetCommandLineArgs();
        var index = Array.IndexOf(args, key);
        if (index < 0 || index + 1 >= args.Length)
            throw new ArgumentException("Expected " + key);
        return args[index + 1];
    }

    public static void Run()
    {
        int exit = 1;
        string folder = null;
        var report = new Report
        {
            unityVersion = Application.unityVersion,
            api = SystemInfo.graphicsDeviceType.ToString(),
            device = SystemInfo.graphicsDeviceName
        };
        try
        {
            folder = Argument("-fateNprOut");
            report.mode = Argument("-fateNprPipeline");
            if (report.unityVersion != "6000.0.0f1" ||
                (report.mode != "rendergraph" && report.mode != "compatibility"))
                throw new InvalidOperationException("Unsupported Editor version or pipeline mode.");
            if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null)
                throw new InvalidOperationException("Editor has no graphics device; omit -nographics.");
            if (!Directory.Exists(folder))
                throw new DirectoryNotFoundException("Missing evidence folder: " + folder);
            Configure(report.mode);
            report.colorSpace = QualitySettings.activeColorSpace.ToString();
            var shader = Shader.Find("Fate/Anime/ProgrammableCel");
            if (shader == null || !shader.isSupported)
                throw new InvalidOperationException("Fate shader is missing or unsupported.");

            var face = Fixture<FaceLab>();
            var faceCamera = FixtureCamera();
            var faceRenderer = FindInFixture<Renderer>("Face threshold (left)");
            report.pairs.Add(Compare(folder, "face", faceCamera, 640, 360, enable =>
            {
                if (enable) Invoke(face, "Refresh");
                else AnimeFaceBinder.Disable(faceRenderer, 0);
            }));

            var detail = Fixture<CharacterDetailLab>();
            var detailCamera = FixtureCamera();
            report.pairs.Add(Compare(folder, "eye", detailCamera, 640, 360, enable =>
            {
                detail.eyeDetail = enable;
                detail.hairDetail = false;
                Invoke(detail, "Refresh");
            }));
            report.pairs.Add(Compare(folder, "hair", detailCamera, 640, 360, enable =>
            {
                detail.eyeDetail = false;
                detail.hairDetail = enable;
                Invoke(detail, "Refresh");
            }));

            var lighting = Fixture<LightingLab>();
            var lightingCamera = FixtureCamera();
            var scene = FindInFixture<Renderer>("Scene light");
            var character = FindInFixture<Renderer>("Character light");
            report.pairs.Add(Compare(folder, "lighting", lightingCamera, 640, 360, enable =>
            {
                if (enable) Invoke(lighting, "Refresh");
                else
                {
                    AnimeLightingBinder.Disable(scene, 0);
                    AnimeLightingBinder.Disable(character, 0);
                }
            }));

            var outline = Fixture<OutlineLab>();
            var outlineCamera = FixtureCamera();
            outline.shadowPixels = 3f;
            outline.litPixels = 3f;
            foreach (var height in new[] { 720, 1080 })
            {
                report.pairs.Add(Compare(folder, "outline" + height, outlineCamera,
                    height * 16 / 9, height, enable =>
                    {
                        outline.outlines = enable;
                        Invoke(outline, "Refresh");
                    }));
            }
            if (ShaderUtil.ShaderHasError(shader))
                throw new InvalidOperationException("The Unity shader compiler reported errors.");
            report.complete = true; // Execution complete only; Python checks comparisons.
            exit = 0;
        }
        catch (Exception error)
        {
            Debug.LogException(error);
        }
        finally
        {
            if (folder != null && Directory.Exists(folder))
                File.WriteAllText(Path.Combine(folder, "captures.json"), JsonUtility.ToJson(report, true) + "\n",
                    new UTF8Encoding(false));
            EditorApplication.Exit(exit);
        }
    }

    internal static void Configure(string mode)
    {
        const string target = "Assets/FateNprHostLabs/Generated";
        Directory.CreateDirectory(target);
        AssetDatabase.Refresh();
        var renderer = ScriptableObject.CreateInstance<UniversalRendererData>();
        renderer.name = "Fate Acceptance Renderer";
        var feature = ScriptableObject.CreateInstance<AnimeOutlineFeature>();
        feature.name = "Fate Anime Outline";
        AssetDatabase.CreateAsset(renderer, AssetDatabase.GenerateUniqueAssetPath(target + "/Renderer.asset"));
        AssetDatabase.AddObjectToAsset(feature, renderer);
        renderer.rendererFeatures.Add(feature);
        renderer.SetDirty();
        EditorUtility.SetDirty(renderer);
        var pipeline = UniversalRenderPipelineAsset.Create(renderer);
        pipeline.renderScale = 1;
        pipeline.msaaSampleCount = 1;
        AssetDatabase.CreateAsset(pipeline, AssetDatabase.GenerateUniqueAssetPath(target + "/Pipeline.asset"));
        AssetDatabase.SaveAssets();
        PlayerSettings.colorSpace = ColorSpace.Linear;
        GraphicsSettings.defaultRenderPipeline = pipeline;
        QualitySettings.renderPipeline = pipeline;
        if (!GraphicsSettings.TryGetRenderPipelineSettings<RenderGraphSettings>(out var settings))
            throw new InvalidOperationException("Unity did not initialize URP RenderGraph settings.");
        bool compatibility = mode == "compatibility";
        settings.enableRenderCompatibilityMode = compatibility;
        if (settings.enableRenderCompatibilityMode != compatibility)
            throw new InvalidOperationException("Requested URP execution mode was not active.");
        if (QualitySettings.activeColorSpace != ColorSpace.Linear)
            throw new InvalidOperationException("Capture must use Linear color space.");
    }

    private static T Fixture<T>() where T : MonoBehaviour
    {
        // Exercise the original sample, not a copied alternate implementation.
        // Drive its setup and parameter changes explicitly without regular scene updates.
        EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        var fixture = new GameObject(typeof(T).Name);
        var script = fixture.AddComponent<T>();
        Invoke(script, "Start");
        return script;
    }

    private static void Invoke(MonoBehaviour script, string method)
    {
        var member = script.GetType().GetMethod(method, BindingFlags.Instance | BindingFlags.NonPublic);
        if (member == null)
            throw new InvalidOperationException(script.GetType().Name + " sample no longer exposes " + method);
        member.Invoke(script, null);
    }

    private static T FindInFixture<T>(string name) where T : Component
    {
        var node = GameObject.Find(name);
        if (node == null || !node.TryGetComponent<T>(out var component))
            throw new InvalidOperationException("Existing sample fixture changed: " + name);
        return component;
    }

    private static Camera FixtureCamera()
    {
        var cameras = UnityEngine.Object.FindObjectsByType<Camera>(FindObjectsSortMode.None);
        if (cameras.Length != 1)
            throw new InvalidOperationException("A lab must provide exactly one camera.");
        return cameras[0];
    }

    private static Pair Compare(string folder, string id, Camera camera, int width, int height, Action<bool> toggle)
    {
        toggle(false);
        var off = Capture(camera, width, height, Path.Combine(folder, id + "-off.png"));
        var repeat = Capture(camera, width, height, null);
        toggle(true);
        var on = Capture(camera, width, height, Path.Combine(folder, id + "-on.png"));
        return new Pair
        {
            id = id, width = width, height = height, changedPixels = Delta(off, on),
            repeatDeltaPixels = Delta(off, repeat)
        };
    }

    private static int Delta(Color32[] a, Color32[] b)
    {
        if (a.Length != b.Length)
            throw new ArgumentException("Incompatible capture dimensions.");
        int n = 0;
        for (int i = 0; i < a.Length; i++)
            if (Math.Abs(a[i].r - b[i].r) > 1 || Math.Abs(a[i].g - b[i].g) > 1 ||
                Math.Abs(a[i].b - b[i].b) > 1)
                n++;
        return n;
    }

    internal static Color32[] Capture(Camera camera, int width, int height, string png)
    {
        var before = RenderTexture.active;
        var target = RenderTexture.GetTemporary(width, height, 24, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB, 1);
        var texture = new Texture2D(width, height, TextureFormat.RGBA32, false, false);
        try
        {
            var request = new UniversalRenderPipeline.SingleCameraRequest { destination = target };
            RenderPipeline.SubmitRenderRequest(camera, request);
            RenderTexture.active = target;
            texture.ReadPixels(new Rect(0, 0, width, height), 0, 0);
            texture.Apply(false);
            if (png != null) File.WriteAllBytes(png, texture.EncodeToPNG());
            return texture.GetPixels32();
        }
        finally
        {
            RenderTexture.active = before;
            RenderTexture.ReleaseTemporary(target);
            UnityEngine.Object.DestroyImmediate(texture);
        }
    }
}
