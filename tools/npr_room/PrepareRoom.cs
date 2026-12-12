using System;
using FateUnityImporter.Editor;
using UnityEditor;
using UnityEditor.Build.Reporting;
using UnityEditor.SceneManagement;
using UnityEngine;

public static class PrepareRoom
{
    const string Scene = "Assets/FateDemo/Scenes/CharacterFoundationDemo.unity";

    public static void Setup()
    {
        FateNprHostCapture.Configure("rendergraph");
        FateRecipeImporter.ImportCharacterFoundationDemoRecipe();
        EditorBuildSettings.scenes = new[] { new EditorBuildSettingsScene(Scene, true) };
        // Preserve dynamically selected shaders in the player.
        foreach (var name in new[] { "Universal Render Pipeline/Lit", "Fate/Anime/ProgrammableCel" })
        {
            var shader = Shader.Find(name);
            if (!shader) throw new InvalidOperationException(name);
            var path = "Assets/Resources/" + name.Split('/')[^1] + ".mat";
            if (!AssetDatabase.LoadAssetAtPath<Material>(path))
                AssetDatabase.CreateAsset(new Material(shader), path);
        }
        PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
        PlayerSettings.defaultScreenWidth = 1280;
        PlayerSettings.defaultScreenHeight = 720;
        PlayerSettings.productName = "Fate Shino Room";
        AssetDatabase.SaveAssets();
    }

    [MenuItem("Fate/Play Shino Room")]
    static void Play()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode ||
            !EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) return;
        FateRecipeImporter.ImportCharacterFoundationDemoRecipe();
        EditorSceneManager.OpenScene(Scene);
        EditorApplication.ExecuteMenuItem("Window/General/Game");
        EditorApplication.EnterPlaymode();
    }

    public static void BuildMac()
    {
        var report = BuildPipeline.BuildPlayer(new[] { Scene },
            Environment.GetEnvironmentVariable("FATE_MAC_APP"), BuildTarget.StandaloneOSX, BuildOptions.None);
        if (report.summary.result != BuildResult.Succeeded)
            throw new InvalidOperationException(report.summary.result.ToString());
    }
}
