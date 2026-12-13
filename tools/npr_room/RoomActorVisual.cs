using System;
using System.Collections.Generic;
using System.Linq;
using Fate.Rendering.Anime;
using UnityEngine;

// The asset ID is symbolic. The recipe never supplies a resource path.
public sealed class RoomActorVisual : MonoBehaviour
{
    public const string Id = "fate.cc0.shino.v1";
    const string Root = "FateShino/";
    [Serializable] sealed class Slot
    {
        public string id, semantic, region, texture;
        public float[] baseColor;
        public float cutoff;
    }
    [Serializable] sealed class Manifest { public int schemaVersion; public Slot[] slots; }
    sealed class Part
    {
        public SkinnedMeshRenderer renderer;
        public Slot[] slots;
        public Material[] standard, cel;
    }
    readonly List<Part> parts = new();
    readonly List<Material> owned = new();
    Renderer capsule;
    GameObject model;

    public void Load(Renderer actor)
    {
        capsule = actor;
        try
        {
            var data = Resources.Load<TextAsset>(Root + "Slots");
            var prefab = Resources.Load<GameObject>(Root + "ShinoFixture");
            if (!data || !prefab) throw new InvalidOperationException("Missing Shino resources");
            var manifest = JsonUtility.FromJson<Manifest>(data.text);
            if (manifest.schemaVersion != 1 || manifest.slots.Length != 17)
                throw new InvalidOperationException("Unexpected Shino manifest");
            var slots = manifest.slots.ToDictionary(s => s.id);
            model = Instantiate(prefab, actor.transform, false);
            model.SetActive(false);
            if (model.GetComponentInChildren<Collider>(true))
                throw new InvalidOperationException("The visual must have no physics components");
            model.transform.localPosition = Vector3.down * actor.transform.localPosition.y;
            foreach (var renderer in model.GetComponentsInChildren<SkinnedMeshRenderer>(true))
            {
                renderer.updateWhenOffscreen = true;
                var materials = renderer.sharedMaterials;
                var part = new Part { renderer = renderer, slots = new Slot[materials.Length],
                    standard = new Material[materials.Length], cel = new Material[materials.Length] };
                for (int i = 0; i < materials.Length; i++)
                {
                    string id = materials[i].name;
                    var slot = slots[id];
                    slots.Remove(id);
                    part.slots[i] = slot;
                    var texture = Resources.Load<Texture2D>(Root + id);
                    if (!texture) throw new InvalidOperationException("Missing texture " + id);
                    part.standard[i] = Make("Universal Render Pipeline/Lit", slot, texture);
                    part.cel[i] = Make("Fate/Anime/ProgrammableCel", slot, texture);
                }
                parts.Add(part);
            }
            if (parts.Count != 3 || slots.Count != 0) throw new InvalidOperationException("Incomplete rig");
            Pose();
            Apply(null);
            model.SetActive(true);
            capsule.enabled = false;
        }
        catch (Exception error)
        {
            Debug.LogWarning("Keeping capsule visual: " + error.Message);
            parts.Clear();
            Destroy(this);
        }
    }

    void Pose()
    {
        var joints = model.GetComponentsInChildren<Transform>(true);
        Transform Bone(string name) => joints.Single(t => t.name == "J_Bip_" + name);
        var head = Bone("C_Head").position;
        var eyes = joints.Where(t => t.name == "J_Adj_L_FaceEye" || t.name == "J_Adj_R_FaceEye").ToArray();
        var front = Vector3.ProjectOnPlane((eyes[0].position + eyes[1].position) * .5f - head, Vector3.up).normalized;
        model.transform.rotation = Quaternion.FromToRotation(front, Vector3.back) * model.transform.rotation;
        foreach (string side in new[]{"L_", "R_"})
        {
            var shoulder = Bone(side + "UpperArm");
            var elbow = Bone(side + "LowerArm");
            var wrist = Bone(side + "Hand");
            var outward = Vector3.right * Mathf.Sign(shoulder.position.x - transform.position.x);
            shoulder.rotation = Quaternion.FromToRotation(elbow.position - shoulder.position,
                Vector3.down + .26f * outward) * shoulder.rotation;
            elbow.rotation = Quaternion.FromToRotation(wrist.position - elbow.position,
                Vector3.down + Vector3.back * (side == "L_" ? .72f : .32f)) * elbow.rotation;
        }
    }

    Material Make(string shaderName, Slot slot, Texture2D texture)
    {
        var shader = Shader.Find(shaderName);
        if (!shader || !shader.isSupported) throw new InvalidOperationException(shaderName);
        var material = new Material(shader) { name = slot.id };
        owned.Add(material);
        var c = slot.baseColor;
        material.SetColor("_BaseColor", new Color(c[0], c[1], c[2], c[3]));
        material.SetTexture("_BaseMap", texture);
        material.SetFloat("_Cutoff", slot.cutoff);
        if (material.HasProperty("_AlphaClip") && slot.cutoff > 0)
        {
            material.SetFloat("_AlphaClip", 1);
            material.EnableKeyword("_ALPHATEST_ON");
            material.renderQueue = 2450;
        }
        return material;
    }

    public void Apply(AnimeRampProfile ramp)
    {
        foreach (var part in parts)
        {
            part.renderer.sharedMaterials = ramp == null ? part.standard : part.cel;
            for (int i = 0; i < part.slots.Length; i++)
            {
                var slot = part.slots[i];
                if (ramp == null) part.renderer.SetPropertyBlock(null, i);
                else AnimeRampBinder.Apply(part.renderer, i, ramp, slot.semantic, slot.region,
                    new Vector3(-.35f, .55f, -1));
            }
        }
    }

    void OnDestroy()
    {
        if (capsule) capsule.enabled = true;
        if (model) Destroy(model);
        foreach (var material in owned) Destroy(material);
    }
}
