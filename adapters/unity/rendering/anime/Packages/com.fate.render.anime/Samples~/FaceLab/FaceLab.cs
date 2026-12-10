// SPDX-License-Identifier: MPL-2.0
using UnityEngine;
using Fate.Rendering.Anime;

// Diagnostic cards, not a production face mesh. All resources are created for Play Mode only.
// Use an empty URP scene so the sample camera does not compete with other cameras.
public sealed class FaceLab : MonoBehaviour
{
    [Range(-180,180)] public float lightYaw=55;
    [Range(-90,90)] public float lightPitch=0;
    [Range(-180,180)] public float headYaw=0;
    [Range(0,0.5f)] public float softness=0.02f;
    public bool protectEyes=true;
    private Material material;
    private Texture2D protectedMap, plainMap;
    private Renderer face, baseline;
    private Transform head;
    private AnimeRampProfile profile;
    private AnimeFaceSettings settings;
    private MaterialPropertyBlock scratch;
    private GameObject fixture;
    private float prevYaw=float.NaN,prevPitch,prevHead,prevSoftness;
    private bool prevProtect;

    private static RampColor C(float r,float g,float b) => new RampColor {r=r,g=g,b=b};
    private static Texture2D MakeMap(bool protect)
    {
        const int n=128;
        // Authored positive-right example: curved threshold plus two eye-shaped protection regions.
        // Linear data texture, not a color image; the green channel never affects base albedo.
        var map=new Texture2D(n,n,TextureFormat.RGBA32,false,true) {wrapMode=TextureWrapMode.Clamp,filterMode=FilterMode.Bilinear};
        var pixels=new Color[n*n];
        for(int y=0;y<n;y++)for(int x=0;x<n;x++)
        {
            float u=(x+0.5f)/n,v=(y+0.5f)/n;
            float threshold=Mathf.Clamp01(0.16f+0.68f*u+0.14f*Mathf.Sin(v*6.2831853f));
            float eyeX=(Mathf.Abs(u-0.5f)-0.19f)/0.12f,eyeY=(v-0.65f)/0.055f;
            float eye=protect?1-Mathf.SmoothStep(0,1,Mathf.Clamp01((eyeX*eyeX+eyeY*eyeY-0.75f)/0.25f)):0;
            pixels[y*n+x]=new Color(threshold,eye,0,1);
        }
        map.SetPixels(pixels);map.Apply(false,true);return map;
    }
    private Renderer Card(string title,float x)
    {
        var o=GameObject.CreatePrimitive(PrimitiveType.Quad);o.name=title;
        o.transform.SetParent(fixture.transform,false);o.transform.localPosition=new Vector3(x,0,0);
        o.transform.localRotation=Quaternion.Euler(0,180,0);o.transform.localScale=Vector3.one*2;
        var r=o.GetComponent<Renderer>();r.sharedMaterial=material;return r;
    }
    private void Start()
    {
        var shader=Shader.Find("Fate/Anime/ProgrammableCel");
        if(shader==null || !shader.isSupported){Debug.LogError("Fate NPR shader missing or unsupported. Check URP and shader import.");enabled=false;return;}
        fixture=new GameObject("Fate Face Lab (temporary)");
        scratch=new MaterialPropertyBlock();
        material=new Material(shader); protectedMap=MakeMap(true);plainMap=MakeMap(false);
        // Three fixed RGB multipliers distinguish shadow/middle/lit bands at 0.35 and 0.65.
        profile=new AnimeRampProfile {schemaVersion=1,id="fate.face.lab",version="0.1.0",track="NPR_ARTISTIC",style="ANIME",
            defaultRamp=new RampDefinition {colors=new[]{C(0.22f,0.14f,0.3f),C(0.65f,0.45f,0.48f),C(1f,0.88f,0.7f)},
            thresholds=new[]{0.35f,0.65f},softness=new[]{0.01f,0.01f},antialias=true},materialOverrides=new RampOverride[0]};
        settings=new AnimeFaceSettings {thresholdMap=protectedMap,shadowCoordinate=0.2f,litCoordinate=0.85f};
        // The camera looks down -Z, so screen-left is world +X.
        face=Card("Face threshold (left)",1.15f);baseline=Card("Normal ramp (right)",-1.15f);
        head=new GameObject("Head axes").transform;head.SetParent(fixture.transform,false);
        var cameraObject=new GameObject("Lab Camera");cameraObject.transform.SetParent(fixture.transform,false);
        cameraObject.transform.position=new Vector3(0,0,5);cameraObject.transform.rotation=Quaternion.Euler(0,180,0);
        var camera=cameraObject.AddComponent<Camera>();camera.orthographic=true;camera.orthographicSize=2.5f;
        camera.clearFlags=CameraClearFlags.SolidColor;camera.backgroundColor=new Color(0.07f,0.08f,0.12f);
        Refresh();
    }
    private void Refresh()
    {
        // Independent head and key rotations prove head-local, not view-dependent, shadow behavior.
        var direction=Quaternion.Euler(-lightPitch,lightYaw,0)*Vector3.forward;
        head.rotation=Quaternion.Euler(0,headYaw,0);
        settings.thresholdMap=protectEyes?protectedMap:plainMap;settings.softness=softness;
        AnimeRampBinder.Apply(face,0,profile,"Skin","Face",direction);
        AnimeFaceBinder.Apply(face,0,head,settings,scratch);
        AnimeRampBinder.Apply(baseline,0,profile,"Generic","",direction);
        prevYaw=lightYaw;prevPitch=lightPitch;prevHead=headYaw;prevSoftness=softness;prevProtect=protectEyes;
    }
    private void Update()
    {
        if(fixture!=null && (prevYaw!=lightYaw || prevPitch!=lightPitch || prevHead!=headYaw || prevSoftness!=softness || prevProtect!=protectEyes)) Refresh();
    }
    private void OnGUI()
    {
        if(fixture==null)return;
        GUILayout.BeginArea(new Rect(12,12,320,190),GUI.skin.box);
        GUILayout.Label("Left: face field | Right: surface normal");
        GUILayout.Label("Light yaw: "+lightYaw.ToString("F1"));lightYaw=GUILayout.HorizontalSlider(lightYaw,-180,180);
        GUILayout.Label("Light pitch: "+lightPitch.ToString("F1"));lightPitch=GUILayout.HorizontalSlider(lightPitch,-90,90);
        GUILayout.Label("Head yaw: "+headYaw.ToString("F1"));headYaw=GUILayout.HorizontalSlider(headYaw,-180,180);
        GUILayout.Label("Softness: "+softness.ToString("F3"));softness=GUILayout.HorizontalSlider(softness,0,0.2f);
        protectEyes=GUILayout.Toggle(protectEyes,"Eye protection");
        GUILayout.EndArea();
    }
    private void OnDestroy()
    {
        if(fixture!=null)Destroy(fixture);if(material!=null)Destroy(material);
        if(protectedMap!=null)Destroy(protectedMap);if(plainMap!=null)Destroy(plainMap);
    }
}
