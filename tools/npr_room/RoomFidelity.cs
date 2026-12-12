using System.Collections;
using FateDemo.DOTS;
using Fate.Rendering.Anime;
using UnityEngine;

// Optional host integration. Staged beside the demo when its anime adapter is installed.
public sealed class RoomFidelity : MonoBehaviour
{
    public const string Standard = "standard";
    public string ActiveId { get; private set; } = Standard;
    public string Source { get; private set; } = "default";
    private RoomActorVisual visual;
    private Renderer pickup;
    private Material original;
    private Material cel;
    private MaterialPropertyBlock originalBlock;
    private AnimeRampProfile ramp;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    private static void Attach()
    {
        var scene = UnityEngine.SceneManagement.SceneManager.GetActiveScene();
        if (scene.path == "Assets/FateDemo/Scenes/CharacterFoundationDemo.unity")
            new GameObject("Room Fidelity").AddComponent<RoomFidelity>();
    }

    private IEnumerator Start()
    {
        yield return null;
        var room = FindAnyObjectByType<CharacterFoundationDemoBootstrap>();
        if (!room || !room.PickupRenderer) yield break;
        pickup = room.PickupRenderer;
        if (room.Recipe && room.Recipe.ActorVisualId == RoomActorVisual.Id)
        {
            visual = room.ActorRenderer.gameObject.AddComponent<RoomActorVisual>();
            visual.Load(room.ActorRenderer);
        }
        var requested = room.Recipe ? room.Recipe.FidelityProfileId : "";
        if (!string.IsNullOrEmpty(requested) && !Select(requested, "recipe.params.fidelity_profile"))
            Debug.LogWarning("Unsupported fidelity profile: " + requested);
    }

    public bool Select(string id) => Select(id, "runtime");

    private bool Select(string id, string source)
    {
        if (!pickup) return false;
        if (id == Standard)
        {
            Restore();
        }
        else
        {
            if (ramp == null)
            {
                var json = Resources.Load<TextAsset>("FateProfiles/programmable-cel-v1");
                if (!json) return false;
                ramp = AnimeRampProfile.Parse(json.text);
            }
            var resolved = ramp.id + "@" + ramp.version;
            if (id != ramp.id && id != resolved) return false;
            id = resolved;
            if (!cel)
            {
                var shader = Shader.Find("Fate/Anime/ProgrammableCel");
                if (!shader || !shader.isSupported) return false;
                cel = new Material(shader);
            }
            if (ActiveId == Standard)
            {
                original = pickup.sharedMaterial;
                originalBlock = new MaterialPropertyBlock();
                pickup.GetPropertyBlock(originalBlock, 0);
                cel.SetColor("_BaseColor", original.color);
                pickup.sharedMaterial = cel;
                try
                {
                    if (visual) visual.Apply(ramp);
                    AnimeRampBinder.Apply(pickup, 0, ramp, "Generic", "", new Vector3(-.35f, .55f, -1));
                }
                catch
                {
                    Restore();
                    throw;
                }
            }
        }
        ActiveId = id;
        Source = source;
        return true;
    }

    private void Restore()
    {
        if (visual) visual.Apply(null);
        if (pickup && original && pickup.sharedMaterial == cel)
        {
            pickup.sharedMaterial = original;
            pickup.SetPropertyBlock(originalBlock.isEmpty ? null : originalBlock, 0);
        }
        original = null;
        ActiveId = Standard;
    }

    private void OnDestroy()
    {
        Restore();
        if (visual) Destroy(visual);
        if (cel) Destroy(cel);
    }
}
