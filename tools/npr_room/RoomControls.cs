using FateDemo.DOTS;
using UnityEngine;

[DefaultExecutionOrder(100)]
public sealed class RoomControls : MonoBehaviour
{
    RoomFidelity profile;
    string cel;
    Transform actor, view;
    Vector3 originalPosition;
    Quaternion originalRotation;
    enum Shot { Follow, Portrait, Overview }
    Shot shot;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Attach()
    {
        if (UnityEngine.SceneManagement.SceneManager.GetActiveScene().path ==
            "Assets/FateDemo/Scenes/CharacterFoundationDemo.unity")
            new GameObject("Room controls").AddComponent<RoomControls>();
    }

    void Start()
    {
        profile = FindAnyObjectByType<RoomFidelity>();
    }

    void BindRoom()
    {
        var room = FindAnyObjectByType<CharacterFoundationDemoBootstrap>();
        if (!room || !room.ActorRenderer) return;
        actor = room.ActorRenderer.transform;
        UpgradePrimitives();
    }

    void BindCamera()
    {
        var camera = Camera.main;
        if (!camera) return;
        view = camera.transform;
        shot = Shot.Follow;
        originalPosition = view.position;
        originalRotation = view.rotation;
        Debug.Log("Room camera bound: " + view.name);
    }

    static void UpgradePrimitives()
    {
        // CreatePrimitive uses built-in materials in a standalone player.
        // Upgrade only the room primitives, before the resolver saves Standard.
        var lit = Resources.Load<Material>("Lit");
        if (!lit || !lit.shader || !lit.shader.isSupported)
        {
            Debug.LogWarning("Room Lit material unavailable. Keeping original materials.");
            return;
        }
        foreach (var label in new[] { "ValidationFloor", "RunTrack", "JumpPad", "Ladder", "ThrowTarget", "PickupProp" })
        {
            var go = GameObject.Find(label);
            if (!go || !go.TryGetComponent<Renderer>(out var renderer)) continue;
            var material = renderer.material;
            if (!material || !material.shader) continue;
            var tint = material.color;
            if (material.shader.name == "Fate/Anime/ProgrammableCel") continue;
            material.shader = lit.shader;
            material.CopyPropertiesFromMaterial(lit);
            material.color = tint;
        }
    }

    void LateUpdate()
    {
        if (!actor || !view) return;
        if (Input.GetKeyDown(KeyCode.C))
        {
            shot = (Shot)(((int)shot + 1) % 3);
            if (shot == Shot.Overview) view.SetPositionAndRotation(originalPosition, originalRotation);
        }
        if (shot == Shot.Overview) return;
        if (shot == Shot.Portrait)
        {
            var face = actor.position + Vector3.up * .67f;
            view.SetPositionAndRotation(face + Vector3.back * .77f, Quaternion.identity);
            return;
        }
        view.position = actor.position + new Vector3(.55f, 1.05f, -3.1f);
        view.LookAt(actor.position + new Vector3(.55f, -.08f, .3f));
    }

    void Update()
    {
        if (!actor) BindRoom();
        if (!view) BindCamera();
        if (!profile) return;
        if (cel == null)
        {
            if (profile.Source != "recipe.params.fidelity_profile") return;
            cel = profile.ActiveId;
            Debug.Log("Room recipe: " + cel);
        }
        if (Input.GetKeyDown(KeyCode.V))
        {
            if (!profile.Select(profile.ActiveId == RoomFidelity.Standard ? cel : RoomFidelity.Standard))
                Debug.LogError("Room profile unavailable");
            else Debug.Log("Room switch: " + profile.ActiveId);
        }
    }

    void OnGUI()
    {
        if (!profile || cel == null) return;
        GUI.Box(new Rect(14, 14, 384, 62), "FATE    /    " +
            (profile.ActiveId == RoomFidelity.Standard ? "Standard" : "Cel") + "       [V]  Switch      [C]  Camera");
        GUI.Label(new Rect(30, 44, 330, 24), "WASD  Move       F  Pick up       G  Throw");
    }
}
