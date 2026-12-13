using System;
using System.IO;
using FateDemo.DOTS;
using FateUnityImporter.Editor;
using Unity.Entities;
using Unity.Mathematics;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.SceneManagement;
using Object = UnityEngine.Object;

public static class RoomProbe
{
    const string Scene = "Assets/FateDemo/Scenes/CharacterFoundationDemo.unity";
    const string Profile = "fate.anime.programmable-cel@0.1.0";
    static string Folder => Environment.GetEnvironmentVariable("FATE_ROOM_OUT");
    static int step = -1, wait;
    static string baseline;
    static EntityManager manager;
    static Entity actor, prop, target;
    static RoomFidelity fidelity;
    static Renderer pickup;
    static bool checkActor;
    static string originalMaterials;
    static Material standard;
    static Color32[] standardPixels, fidelityPixels;
    static string hitResult;
    static int launchFrame;

    public static void Run()
    {
        FateNprHostCapture.Configure("rendergraph");
        FateRecipeImporter.ImportCharacterFoundationDemoRecipe();
        // Re-import through the same entry to exercise updates to the generated asset.
        FateRecipeImporter.ImportCharacterFoundationDemoRecipe();
        EditorSceneManager.OpenScene(Scene);
        SessionState.SetBool("FateRoomRunning", true);
        EditorApplication.EnterPlaymode();
    }

    [InitializeOnLoadMethod]
    static void Resume()
    {
        if (SessionState.GetBool("FateRoomRunning", false))
            EditorApplication.update += Tick;
    }

    static Entity Singleton<T>() where T : unmanaged, IComponentData
    {
        using var query = manager.CreateEntityQuery(ComponentType.ReadOnly<T>());
        return query.GetSingletonEntity();
    }

    static void Check(bool value, string label)
    {
        if (!value) throw new InvalidOperationException(label);
    }

    static string State()
    {
        var a = manager.GetComponentData<CharacterFoundationActor>(actor);
        var p = manager.GetComponentData<CharacterFoundationProp>(prop);
        var player = GameObject.Find("Actor");
        var collider = pickup.GetComponent<Collider>();
        var capsule = player.GetComponent<CapsuleCollider>();
        var identity = $"capsule={capsule.GetEntityId()} enabled={capsule.enabled} bounds={capsule.bounds}";
        if (checkActor)
        {
            var skins = player.GetComponentsInChildren<SkinnedMeshRenderer>();
            Check(skins.Length == 3 && capsule.enabled && player.GetComponentsInChildren<Collider>().Length == 1 &&
                !player.GetComponent<Renderer>().enabled, "Actor visual or collider mismatch");
            foreach (var skin in skins)
            {
                identity += $" skin={skin.GetEntityId()} mesh={skin.sharedMesh.GetEntityId()} root={skin.rootBone.GetEntityId()}";
                foreach (var m in skin.sharedMaterials)
                    identity += $" texture={m.GetTexture("_BaseMap").GetEntityId()}";
            }
        }
        return identity + $" {actor} held={a.HeldProp} {JsonUtility.ToJson(a)} {prop} {JsonUtility.ToJson(p)} " +
            $"{player.GetEntityId()} {player.transform.position} {player.GetComponent<Collider>().GetEntityId()} " +
            $"{pickup.GetEntityId()} {pickup.GetComponent<MeshFilter>().sharedMesh.GetEntityId()} " +
            $"{collider.GetEntityId()} {collider.enabled} {collider.bounds} {pickup.transform.position}";
    }

    static void Capture(string name)
    {
        var state = State();
        if (baseline == null) baseline = state;
        Check(state == baseline, "State drift at " + name);
        if (checkActor)
        {
            int count = 0;
            string materials = "";
            string expected = fidelity.ActiveId == RoomFidelity.Standard ? "Universal Render Pipeline/Lit" : "Fate/Anime/ProgrammableCel";
            foreach (var skin in GameObject.Find("Actor").GetComponentsInChildren<SkinnedMeshRenderer>())
            foreach (var material in skin.sharedMaterials)
            {
                Check(material.shader.name == expected && !ShaderUtil.ShaderHasError(material.shader), "Unexpected actor shader");
                materials += $" {material.name}={material.GetEntityId()}";
                count++;
            }
            Check(count == 17, "Incomplete actor");
            if (name == "A") originalMaterials = materials;
            if (name == "A2") Check(materials == originalMaterials, "Actor materials not restored");
            File.AppendAllText(Path.Combine(Folder,"actor.txt"), $"{name} {expected} {materials}\n");
        }
        var mat = pickup.sharedMaterial;
        var block = new MaterialPropertyBlock();
        pickup.GetPropertyBlock(block, 0);
        File.AppendAllText(Path.Combine(Folder,"trace.txt"),
            $"{name} frame={Time.frameCount} profile={fidelity.ActiveId} source={fidelity.Source} material={mat.GetEntityId()} shader={mat.shader.name} bands={block.GetFloat("_FateRampCount")} state={state}\n");
        Check(!ShaderUtil.ShaderHasError(mat.shader), "Shader error");
        var camera = Camera.main;
        var pos = camera.transform.position;
        var rot = camera.transform.rotation;
        var pixels = FateNprHostCapture.Capture(camera, 1280, 720, Path.Combine(Folder, name+".png"));
        try
        {
            if (checkActor)
            {
                camera.transform.position = new Vector3(.32f, 1.38f, -1.54f);
                camera.transform.LookAt(new Vector3(0, .91f, 0));
                FateNprHostCapture.Capture(camera, 1280, 720, Path.Combine(Folder, name+"-actor.png"));
            }
            camera.transform.position = new Vector3(-2, 3, 5);
            camera.transform.LookAt(new Vector3(1, .65f, 1));
            FateNprHostCapture.Capture(camera, 1280, 720, Path.Combine(Folder, name+"-side.png"));
        }
        finally { camera.transform.SetPositionAndRotation(pos, rot); }
        if (name == "A") { standard = mat; standardPixels = pixels; }
        if (name == "B")
        {
            fidelityPixels = pixels;
            Check(mat != standard && block.GetFloat("_FateRampCount") > 0, "No active cel ramp");
        }
        if (name == "A2")
        {
            int changed = 0, drift = 0;
            for (int i = 0; i < pixels.Length; i++)
            {
                if (!standardPixels[i].Equals(fidelityPixels[i])) changed++;
                if (!standardPixels[i].Equals(pixels[i])) drift++;
            }
            File.AppendAllText(Path.Combine(Folder,"trace.txt"), $"changed={changed} drift={drift}\n");
            Check(mat == standard && changed > 0 && changed < pixels.Length && drift == 0, "A/B/A restore");
        }
    }

    static void Tick()
    {
        if (!EditorApplication.isPlaying || Time.frameCount < 30 || Time.frameCount < wait) return;
        try
        {
            if (step == -1)
            {
                // Initialize the render pipeline before taking either comparison frame.
                FateNprHostCapture.Capture(Camera.main, 1280, 720, Path.Combine(Folder, "warmup.png"));
            }
            else if (step == 0)
            {
                Check(Application.isPlaying && SceneManager.GetActiveScene().path == Scene, "Wrong scene");
                var room = Object.FindAnyObjectByType<CharacterFoundationDemoBootstrap>();
                Time.captureDeltaTime = 1f / 60f;
                checkActor = File.Exists(Path.Combine(Folder, "Slots.json"));
                Check(room.Recipe.ActorVisualId == (checkActor ? RoomActorVisual.Id : ""), "Actor recipe mismatch");
                if (!checkActor)
                    Check(room.ActorRenderer.enabled && !room.ActorRenderer.GetComponentInChildren<SkinnedMeshRenderer>(),
                        "Old recipe must retain the capsule visual");
                pickup = room.PickupRenderer;
                fidelity = Object.FindAnyObjectByType<RoomFidelity>();
                manager = World.DefaultGameObjectInjectionWorld.EntityManager;
                actor = Singleton<CharacterFoundationActor>();
                prop = Singleton<CharacterFoundationProp>();
                target = Singleton<CharacterFoundationTarget>();
                File.WriteAllText(Path.Combine(Folder,"trace.txt"),
                    $"play={Application.isPlaying} scene={Scene} recipe={room.Recipe.RecipeId} requested={room.Recipe.FidelityProfileId} api={SystemInfo.graphicsDeviceType} device={SystemInfo.graphicsDeviceName}\n");
                Check(fidelity.Source == "recipe.params.fidelity_profile" && fidelity.ActiveId == Profile, "Recipe selection");
                Capture("recipe");
                Check(fidelity.Select(RoomFidelity.Standard), "Standard");
            }
            else if (step == 1)
            {
                Capture("A");
                Check(fidelity.Select(Profile), "Fidelity");
                Check(!fidelity.Select(Profile+"-unsupported") && fidelity.ActiveId == Profile, "Unknown profile");
            }
            else if (step == 2)
            {
                Capture("B");
                Check(fidelity.Select(RoomFidelity.Standard), "Restore");
            }
            else if (step == 3) Capture("A2");
            else if (step == 4 || step == 6)
            {
                Check(fidelity.Select(step == 4 ? RoomFidelity.Standard : Profile), "Interaction profile");
                var a = manager.GetComponentData<CharacterFoundationActor>(actor);
                a.HitTarget = 0;
                manager.SetComponentData(actor,a);
                var t = manager.GetComponentData<CharacterFoundationTarget>(target);
                var p = manager.GetComponentData<CharacterFoundationProp>(prop);
                p.Position = t.Position - new float3(t.RadiusMeters + .35f, 0, 0);
                p.Velocity = new float3(6,0,0);
                launchFrame = Time.frameCount;
                p.WasThrown = 1;
                manager.SetComponentData(prop,p);
                File.AppendAllText(Path.Combine(Folder,"trace.txt"), $"seed {fidelity.ActiveId} frame={Time.frameCount} hit={a.HitTarget} prop={JsonUtility.ToJson(p)}\n");
            }
            else
            {
                var a = manager.GetComponentData<CharacterFoundationActor>(actor);
                var p = manager.GetComponentData<CharacterFoundationProp>(prop);
                if (a.HitTarget == 0 && Time.frameCount - launchFrame < 20) return;
                var result = (Time.frameCount - launchFrame) + " " + JsonUtility.ToJson(p);
                if (step == 5) hitResult = result;
                else Check(result == hitResult, "Different hit timing or prop trajectory");
                File.AppendAllText(Path.Combine(Folder,"trace.txt"), $"result {fidelity.ActiveId} frame={Time.frameCount} hit={a.HitTarget} prop={JsonUtility.ToJson(p)}\n");
                Check(a.HitTarget == 1, "Target hit");
                if (step == 7) { Finish(0); return; }
            }
            step++;
            wait = Time.frameCount + 3;
        }
        catch (Exception e) { Debug.LogException(e); Finish(1); }
    }
    static void Finish(int code)
    {
        Time.captureDeltaTime = 0;
        EditorApplication.update -= Tick;
        SessionState.SetBool("FateRoomRunning", false);
        EditorApplication.Exit(code);
    }
}
