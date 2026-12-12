// SPDX-License-Identifier: MPL-2.0
// Staged test project only. Never loaded by the Fate world runtime.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;
using Fate.Rendering.Anime;

public static class FateNprCharacterCapture
{
    private const string Root = "Assets/FateNprCharacter";
    [Serializable] private class Slot
    {
        public string id, source, semantic, region, texture;
        public float cutoff;
        public float[] baseColor;
        public bool outline;
    }
    [Serializable] private class Slots { public int schemaVersion; public Slot[] slots; }
    [Serializable] private class Report
    {
        public string unity, device, api;
        public int slots, skinnedParts;
        public int[] changedPixels = new int[3];
        public bool captured;
        public OutlineEvidence outlineProbe;
    }
    [Serializable] private sealed class OutlineEvidence
    {
        public int exposedSilhouettePixels, coveredControlPixels, leakedPixels;
    }
    private static bool Changed(Color32 a, Color32 b) =>
        Math.Abs(a.r-b.r)>1 || Math.Abs(a.g-b.g)>1 || Math.Abs(a.b-b.b)>1;

    private static readonly AnimeOutlineSettings FineOutline =
        new AnimeOutlineSettings { shadowPixels=1.25f, litPixels=.75f };

    private static AnimeOutlineSettings OutlineFor(Slot slot, AnimeOutlineSettings fallback)
    {
        return slot.semantic=="Hair" || slot.source=="F00_001_01_Bottoms_01_CLOTH" ? FineOutline : fallback;
    }

    private static OutlineEvidence CaptureOutline(string folder, Camera camera, Transform basis, float unit,
        Vector3 focus, GameObject actor, Renderer table, Renderer prop, List<Binding> bindings, AnimeOutlineSettings outline)
    {
        const int w=1280, h=720;
        Vector3 front=basis.forward;
        camera.transform.position=focus+front*unit*4f+Vector3.up*unit*.12f;
        camera.transform.LookAt(focus);
        // The dedicated opaque occluder crosses both sides of the torso silhouette.
        // Leave clothing, face, hair, lighting, camera and rendered pose identical within each pair.
        table.transform.SetPositionAndRotation(focus+front*unit*.88f-Vector3.up*unit*.42f,basis.rotation);
        table.transform.localScale=new Vector3(unit*2.9f,unit*.28f,unit*.18f);
        prop.enabled=false;

        void Toggle(bool on)
        {
            foreach(var b in bindings)
            {
                if(!b.data.outline) continue;
                if(on) AnimeOutlineBinder.Apply(b.renderer,b.slot,OutlineFor(b.data,outline));
                else AnimeOutlineBinder.Disable(b.renderer,b.slot);
            }
        }
        Color32[] Frame(string name) => FateNprHostCapture.Capture(camera,w,h,Path.Combine(folder,name+".png"));

        Toggle(false);
        var off=Frame("outline-character-off");
        Toggle(true);
        var on=Frame("outline-character-on");
        table.enabled=false;
        Toggle(false);
        var openOff=Frame("outline-control-off");
        Toggle(true);
        var openOn=Frame("outline-control-on");

        actor.SetActive(false);
        camera.backgroundColor=Color.black;
        table.enabled=true;
        var coverage=Frame("outline-table-mask");
        bool Covered(int p) => Changed(coverage[p],new Color32(0,0,0,255));

        var result=new OutlineEvidence();
        var mask=new Color32[w*h];
        var bg=openOff[0];
        if(!Changed(bg,off[0]) && !Changed(bg,on[0]))
        {
            for(int y=1;y<h-1;y++) for(int x=1;x<w-1;x++)
            {
                int p=y*w+x;
                bool changed=Changed(off[p],on[p]), controlChanged=Changed(openOff[p],openOn[p]);
                bool covered=Covered(p);
                bool interior=covered && Covered(p-1) && Covered(p+1) && Covered(p-w) && Covered(p+w)
                    && Covered(p-w-1) && Covered(p-w+1) && Covered(p+w-1) && Covered(p+w+1);
                bool exterior=!covered && !Covered(p-1) && !Covered(p+1) && !Covered(p-w) && !Covered(p+w);
                if(interior && controlChanged)
                {
                    result.coveredControlPixels++;
                    mask[p]=new Color32(245,200,60,255);
                }
                if(interior && changed)
                {
                    result.leakedPixels++;
                    mask[p]=new Color32(255,35,68,255);
                }
                if(exterior && changed && controlChanged && !Changed(off[p],bg) && !Changed(openOff[p],bg))
                {
                    result.exposedSilhouettePixels++;
                    mask[p]=new Color32(65,235,160,255);
                }
            }
        }
        var diff=new Texture2D(w,h,TextureFormat.RGBA32,false,false);
        try
        {
            diff.SetPixels32(mask);
            diff.Apply(false);
            File.WriteAllBytes(Path.Combine(folder,"outline-difference-mask.png"),diff.EncodeToPNG());
        }
        finally { UnityEngine.Object.DestroyImmediate(diff); }
        return result;
    }
    private class Binding { public Renderer renderer; public int slot; public Slot data; }

    private static T Load<T>(string path) where T : UnityEngine.Object
    {
        var asset = AssetDatabase.LoadAssetAtPath<T>(path);
        if (asset == null) throw new IOException("Missing character fixture asset: " + path);
        return asset;
    }
    private static RampColor C(float r,float g,float b) => new RampColor { r=r,g=g,b=b };
    private static Transform Bone(GameObject obj,string name)
    {
        return obj.GetComponentsInChildren<Transform>(true).Single(t=>t.name==name);
    }
    private static Texture2D DataMap(Func<float,float,Color> f)
    {
        const int n=64;
        var t=new Texture2D(n,n,TextureFormat.RGBA32,false,true) { wrapMode=TextureWrapMode.Clamp };
        var pixels=new Color[n*n];
        for(int j=0;j<n;j++) for(int i=0;i<n;i++) pixels[j*n+i]=f((i+.5f)/n,(j+.5f)/n);
        t.SetPixels(pixels);
        t.Apply(false,true);
        return t;
    }
    private static Renderer FixtureMesh(string name,PrimitiveType type,Vector3 pos,Vector3 scale,Shader shader,Color tint)
    {
        var o=GameObject.CreatePrimitive(type);
        o.name=name; o.transform.position=pos; o.transform.localScale=scale;
        var r=o.GetComponent<Renderer>();
        r.sharedMaterial=new Material(shader);
        r.sharedMaterial.SetColor("_BaseColor",tint);
        return r;
    }
    private static string Output()
    {
        var args=Environment.GetCommandLineArgs();
        int n=Array.IndexOf(args,"-fateNprCharacterOut");
        if(n<0 || n+1>=args.Length || !Directory.Exists(args[n+1]))
            throw new IOException("Missing -fateNprCharacterOut directory.");
        return args[n+1];
    }
    private static void CaptureMotion(string output, GameObject actor, Camera camera, Transform basis,
        Vector3 forward, Vector3 key, float unit, List<Binding> bindings, AnimeFaceSettings face, Renderer table)
    {
        var folder = Path.Combine(output, "motion");
        Directory.CreateDirectory(folder);
        var bones = actor.GetComponentsInChildren<Transform>(true);
        var rotations = bones.Select(t => t.localRotation).ToArray();
        // Synchronous Editor captures have no animation update between render requests.
        var skins = actor.GetComponentsInChildren<SkinnedMeshRenderer>();
        var previews = new List<(SkinnedMeshRenderer skin, MeshRenderer renderer, Mesh mesh)>();
        var block = new MaterialPropertyBlock();
        var supports = new GameObject("Motion table legs");
        var basisPosition = basis.position;
        var basisRotation = basis.rotation;
        var cameraPosition = camera.transform.position;
        var cameraRotation = camera.transform.rotation;

        Transform Joint(string name) => Bone(actor, "J_Bip_" + name);
        void Aim(Transform joint, Transform child, Vector3 direction)
        {
            joint.rotation = Quaternion.FromToRotation(child.position - joint.position, direction) * joint.rotation;
        }
        try
        {
            foreach (var skin in skins)
            {
                var child = new GameObject("Pose preview", typeof(MeshFilter), typeof(MeshRenderer));
                child.transform.SetParent(skin.transform, false);
                var preview = child.GetComponent<MeshRenderer>();
                preview.sharedMaterials = skin.sharedMaterials;
                var mesh = new Mesh();
                child.GetComponent<MeshFilter>().sharedMesh = mesh;
                previews.Add((skin, preview, mesh));
                skin.enabled = false;
            }
            var hips = Joint("C_Hips");
            var head = Joint("C_Head");
            hips.rotation = Quaternion.AngleAxis(3, forward) * hips.rotation;
            var spine = Joint("C_Spine");
            spine.rotation = Quaternion.AngleAxis(-4, forward) * spine.rotation;
            foreach (var limb in new[] {"L", "R"})
            {
                bool left = limb == "L";
                var shoulder = Joint(limb + "_Shoulder");
                var upper = Joint(limb + "_UpperArm");
                var elbow = Joint(limb + "_LowerArm");
                var hand = Joint(limb + "_Hand");
                var outward = Vector3.ProjectOnPlane(upper.position - spine.position, forward);
                outward = Vector3.ProjectOnPlane(outward, Vector3.up).normalized;
                Aim(shoulder, upper, outward - Vector3.up * .18f);
                Aim(upper, elbow, outward * (left ? .34f : .22f) - Vector3.up + forward * (left ? .09f : .03f));
                Aim(elbow, hand, outward * (left ? -.18f : .12f) - Vector3.up + forward * (left ? .94f : .35f));
                Aim(hand, Joint(limb + "_Middle1"), -Vector3.up + forward * (left ? .32f : .13f));
                foreach (var finger in new[] {"Index", "Middle", "Ring", "Little"})
                {
                    var first = Joint(limb + "_" + finger + "1");
                    var second = Joint(limb + "_" + finger + "2");
                    var third = Joint(limb + "_" + finger + "3");
                    Aim(first, second, (second.position - first.position).normalized - outward * .24f);
                    Aim(second, third, (third.position - second.position).normalized - outward * .30f);
                }
            }
            var neck = Joint("C_Neck");
            var neckRest = neck.localRotation;
            var headRest = head.localRotation;
            var headWorldRest = head.rotation;
            var feet = (Joint("L_Foot").position + Joint("R_Foot").position) * .5f;
            var height = head.position.y - feet.y;
            float bottom = feet.y - unit * .16f;
            float legHeight = table.bounds.min.y - bottom;
            table.GetPropertyBlock(block, 0);
            foreach (int x in new[] {-1, 1})
            foreach (int z in new[] {-1, 1})
            {
                var leg = GameObject.CreatePrimitive(PrimitiveType.Cube);
                leg.transform.SetParent(supports.transform, false);
                leg.transform.position = new Vector3(table.bounds.center.x + x * unit * .84f,
                    bottom + legHeight * .5f, table.bounds.center.z + z * unit * .32f);
                leg.transform.localScale = new Vector3(unit * .085f, legHeight, unit * .085f);
                var legRenderer = leg.GetComponent<Renderer>();
                legRenderer.sharedMaterial = table.sharedMaterial;
                legRenderer.SetPropertyBlock(block, 0);
            }
            var trace = new System.Text.StringBuilder("frame,headYaw,cameraYaw,distance,faceX,faceY,keyX,keyY,keyZ\n");
            for (int frame = 0; frame < 48; frame++)
            {
                float turn = Mathf.SmoothStep(0, 1, Mathf.Clamp01(frame / 18f));
                float travel = Mathf.SmoothStep(0, 1, Mathf.Clamp01((frame - 21) / 26f));
                float yaw = Mathf.Lerp(-14, 18, turn);
                neck.localRotation = neckRest;
                head.localRotation = headRest;
                neck.rotation = Quaternion.AngleAxis(yaw * .35f, Vector3.up) * neck.rotation;
                head.rotation = Quaternion.AngleAxis(yaw * .65f, Vector3.up) * head.rotation;
                basis.SetPositionAndRotation(head.position, head.rotation * Quaternion.Inverse(headWorldRest) * basisRotation);
                foreach (var b in bindings)
                    if (b.data.source == "F00_000_00_Face_00_SKIN")
                        AnimeFaceBinder.Apply(b.renderer, b.slot, basis, face);
                foreach (var item in previews)
                {
                    item.skin.BakeMesh(item.mesh, true);
                    item.mesh.RecalculateBounds();
                    for (int slot = 0; slot < item.mesh.subMeshCount; slot++)
                    {
                        item.skin.GetPropertyBlock(block, slot);
                        item.renderer.SetPropertyBlock(block, slot);
                    }
                }
                float orbit = Mathf.Lerp(-8, 20, travel);
                float distance = Mathf.Lerp(1.95f * unit, 2.32f * height, travel);
                Vector3 focus = Vector3.Lerp(head.position - Vector3.up * (.04f * unit),
                    feet + Vector3.up * (.49f * height), travel);
                camera.transform.position = focus + Quaternion.AngleAxis(orbit, Vector3.up) * forward * distance + Vector3.up * unit * .1f;
                camera.transform.LookAt(focus);
                FateNprHostCapture.Capture(camera,1280,720,Path.Combine(folder,$"frame-{frame:D3}.png"));
                var uv = camera.WorldToViewportPoint(head.position);
                trace.AppendLine(FormattableString.Invariant($"{frame},{yaw:R},{orbit:R},{distance:R},{uv.x:R},{uv.y:R},{key.x:R},{key.y:R},{key.z:R}"));
            }
            File.WriteAllText(Path.Combine(folder,"frames.csv"), trace.ToString());
        }
        finally
        {
            foreach (var item in previews)
            {
                item.skin.enabled = true;
                UnityEngine.Object.DestroyImmediate(item.renderer.gameObject);
                UnityEngine.Object.DestroyImmediate(item.mesh);
            }
            UnityEngine.Object.DestroyImmediate(supports);
            for (int i=0;i<bones.Length;i++) bones[i].localRotation = rotations[i];
            camera.transform.SetPositionAndRotation(cameraPosition,cameraRotation);
            basis.SetPositionAndRotation(basisPosition,basisRotation);
            foreach (var b in bindings)
                if (b.data.source=="F00_000_00_Face_00_SKIN") AnimeFaceBinder.Apply(b.renderer,b.slot,basis,face);
        }
    }

    public static void Run()
    {
        string output=null;
        int exit=1;
        var report=new Report {unity=Application.unityVersion,device=SystemInfo.graphicsDeviceName,api=SystemInfo.graphicsDeviceType.ToString()};
        try
        {
            output=Output();
            if(report.unity!="6000.4.2f1" || SystemInfo.graphicsDeviceType==GraphicsDeviceType.Null)
                throw new InvalidOperationException("This fixture requires pinned Unity with a real graphics device.");
            FateNprHostCapture.Configure("rendergraph");
            EditorSceneManager.NewScene(NewSceneSetup.EmptyScene,NewSceneMode.Single);
            var shader=Shader.Find("Fate/Anime/ProgrammableCel");
            if(shader==null || !shader.isSupported) throw new InvalidOperationException("Fate shader missing.");
            var slots=JsonUtility.FromJson<Slots>(Load<TextAsset>(Root+"/Slots.json").text);
            if(slots.schemaVersion!=1 || slots.slots.Length!=17) throw new ArgumentException("Unrecognized explicit slot manifest.");
            var known=slots.slots.ToDictionary(s=>s.id,StringComparer.Ordinal);
            var fixture=(GameObject)PrefabUtility.InstantiatePrefab(Load<GameObject>(Root+"/ShinoFixture.fbx"));
            var all=fixture.GetComponentsInChildren<SkinnedMeshRenderer>(true);
            if(all.Length!=3) throw new InvalidOperationException("FBX import did not preserve all skinned meshes.");
            report.skinnedParts=all.Length;
            var bindings=new List<Binding>();
            var seen=new HashSet<string>(StringComparer.Ordinal);
            foreach(var r in all)
            {
                var mats=r.sharedMaterials;
                var mesh=r.sharedMesh;
                if(mesh==null || mesh.subMeshCount!=mats.Length)
                    throw new InvalidOperationException("Unexpected FBX submesh layout.");
                for(int i=0;i<mats.Length;i++)
                {
                    if(mats[i]==null || !known.TryGetValue(mats[i].name,out var row))
                        throw new InvalidOperationException("Unmapped imported material: "+mats[i]?.name);
                    AnimeRampProfile.ValidateKey(row.semantic,row.region);
                    seen.Add(row.id);
                    var m=new Material(shader) {name=row.id};
                    m.SetTexture("_BaseMap",Load<Texture2D>(Root+"/"+row.texture));
                    m.SetFloat("_Cutoff",row.cutoff);
                    m.SetColor("_BaseColor",new Color(row.baseColor[0],row.baseColor[1],row.baseColor[2],row.baseColor[3]));
                    mats[i]=m;
                    bindings.Add(new Binding {renderer=r,slot=i,data=row});
                }
                r.sharedMaterials=mats;
                r.updateWhenOffscreen=true;
            }
            if(seen.Count!=known.Count || bindings.Count!=known.Count)
                throw new InvalidOperationException("Not all authored slots bound exactly once.");
            report.slots=seen.Count;
            var head=Bone(fixture,"J_Bip_C_Head");
            var l=Bone(fixture,"J_Adj_L_FaceEye").position;
            var rEye=Bone(fixture,"J_Adj_R_FaceEye").position;
            Vector3 front=Vector3.ProjectOnPlane((l+rEye)*.5f-head.position,Vector3.up).normalized;
            if(front.sqrMagnitude<.5f) throw new InvalidOperationException("No stable character front direction.");
            Vector3 side=Vector3.Cross(Vector3.up,front);
            var faceBasis=new GameObject("Character face frame").transform;
            faceBasis.SetPositionAndRotation(head.position,Quaternion.LookRotation(front));
            var hips=Bone(fixture,"J_Bip_C_Hips").position;
            float y=Math.Abs(head.position.y-hips.y);
            if(y<.05f) throw new InvalidOperationException("Unrecognized FBX model scale.");
            var ramp=new AnimeRampProfile {schemaVersion=1,id="fate.fixture.shino",version="0.1.0",
                track="NPR_ARTISTIC",style="ANIME",materialOverrides=Array.Empty<RampOverride>(),
                defaultRamp=new RampDefinition {colors=new[]{C(.33f,.31f,.45f),C(.67f,.65f,.8f),C(1,1,1)},
                    thresholds=new[]{.38f,.66f},softness=new[]{.015f,.02f},antialias=true}};
            var art=AnimeLightingProfile.Parse(Load<TextAsset>(Root+"/indoor.json").text);
            var outline=new AnimeOutlineSettings {shadowPixels=3,litPixels=2};
            // Diagnostic masks, not approved production maps. No reflections or cast shadows claimed.
            var faceMap=DataMap((u,v)=>new Color(.25f+u*.5f,
                Mathf.Clamp01(1-Mathf.Abs(v-.59f)*12f),0,1));
            var eyeMap=DataMap((u,v)=> new Color(Mathf.Clamp01(1-Vector2.Distance(new Vector2(u,v),new Vector2(.5f,.5f))*2),
                0,Mathf.Clamp01(.5f-v),1));
            var hairMap=DataMap((u,v)=>new Color(1,.5f,.45f+.5f*v,.6f));
            var eyeSettings=new AnimeEyeSettings {mask=eyeMap};
            var hairSettings=new AnimeHairSettings {flowMask=hairMap};
            var faceSettings=new AnimeFaceSettings {thresholdMap=faceMap};
            var key=(front-side*.45f+Vector3.up*.65f).normalized;
            // Compare color and face shading under the same world-space key direction.
            art.character.key.direction=key;
            var table=FixtureMesh("Foreground occluder – wood",PrimitiveType.Cube,
                hips+front*y*.72f+side*y*.85f-Vector3.up*y*.52f,
                new Vector3(y*1.9f,y*.10f,y*.82f),shader,new Color(.54f,.30f,.24f));
            var prop=FixtureMesh("Independent prop – ceramic",PrimitiveType.Sphere,
                table.transform.position+Vector3.up*y*.20f,
                new Vector3(y*.30f,y*.35f,y*.30f),shader,new Color(.32f,.68f,.64f));
            AnimeRampBinder.Apply(table,0,ramp,"Wood","",key);
            AnimeRampBinder.Apply(prop,0,ramp,"Stone","",key);
            var camera=new GameObject("Combined NPR acceptance camera").AddComponent<Camera>();
            camera.clearFlags=CameraClearFlags.SolidColor; camera.backgroundColor=new Color(.15f,.22f,.25f);
            camera.fieldOfView=37; camera.nearClipPlane=.01f;
            var focus=(head.position+hips)*.5f;
            for(int k=0;k<3;k++)
            {
                float angle=(k-1)*35f;
                camera.transform.position=focus+Quaternion.AngleAxis(angle,Vector3.up)*front*y*4.0f+Vector3.up*y*.12f;
                camera.transform.LookAt(focus);
                foreach(var b in bindings)
                {
                    var d=b.data;
                    AnimeRampBinder.Apply(b.renderer,b.slot,ramp,d.semantic,d.region,key);
                    AnimeFaceBinder.Disable(b.renderer,b.slot);
                    AnimeDetailBinder.Disable(b.renderer,b.slot);
                    AnimeOutlineBinder.Disable(b.renderer,b.slot);
                    AnimeLightingBinder.Disable(b.renderer,b.slot);
                }
                var off=FateNprHostCapture.Capture(camera,1280,720,Path.Combine(output,$"character{k}-off.png"));
                foreach(var b in bindings)
                {
                    var d=b.data;
                    if(d.source=="F00_000_00_Face_00_SKIN") AnimeFaceBinder.Apply(b.renderer,b.slot,faceBasis,faceSettings);
                    else if(d.source=="F00_000_00_EyeIris_00_EYE") AnimeDetailBinder.ApplyEye(b.renderer,b.slot,eyeSettings);
                    else if(d.semantic=="Hair") AnimeDetailBinder.ApplyHair(b.renderer,b.slot,hairSettings);
                    if(d.outline) AnimeOutlineBinder.Apply(b.renderer,b.slot,OutlineFor(b.data,outline));
                    AnimeLightingBinder.Apply(b.renderer,b.slot,art,true,d.semantic,d.region);
                }
                var on=FateNprHostCapture.Capture(camera,1280,720,Path.Combine(output,$"character{k}-on.png"));
                report.changedPixels[k]=off.Zip(on,Changed).Count(x=>x);
                if(report.changedPixels[k]<64 || report.changedPixels[k]>off.Length*.65)
                    throw new InvalidOperationException("Missing or implausible localized combined A/B evidence.");
            }
            if (Array.IndexOf(Environment.GetCommandLineArgs(), "-fateNprMotion") >= 0)
                CaptureMotion(output, fixture, camera, faceBasis, front, key, y, bindings, faceSettings, table);
            report.outlineProbe=CaptureOutline(output,camera,faceBasis,y,focus,fixture,table,prop,bindings,outline);
            if(report.outlineProbe.exposedSilhouettePixels<16 || report.outlineProbe.coveredControlPixels<16
                || report.outlineProbe.leakedPixels!=0)
                throw new InvalidOperationException("Isolated character outline/foreground occlusion probe failed. See masks and controls.");
            if(ShaderUtil.ShaderHasError(shader)) throw new InvalidOperationException("Fate shader failed to compile.");
            report.captured=true; exit=0;
        }
        catch(Exception e) { Debug.LogException(e); }
        finally
        {
            if(output!=null) File.WriteAllText(Path.Combine(output,"character.json"),JsonUtility.ToJson(report,true)+"\n");
            EditorApplication.Exit(exit);
        }
    }
}
