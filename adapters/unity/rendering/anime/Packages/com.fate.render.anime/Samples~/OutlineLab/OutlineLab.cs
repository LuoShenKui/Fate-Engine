// SPDX-License-Identifier: MPL-2.0
using UnityEngine;
using Fate.Rendering.Anime;

// Requires AnimeOutlineFeature on the active URP Renderer Data asset. Generated
// primitive fixtures only; no changes to source assets, world state or colliders.
public sealed class OutlineLab : MonoBehaviour
{
    [Range(0,16)] public float shadowPixels=5;
    [Range(0,16)] public float litPixels=2;
    [Range(-180,180)] public float lightYaw=45;
    public bool outlines=true;
    public bool colored=true;
    public bool orthographic;
    private GameObject fixture;
    private Material material;
    private Camera labCamera;
    private Renderer[] renderers;
    private AnimeRampProfile profile;
    private readonly AnimeOutlineSettings settings=new AnimeOutlineSettings();
    private MaterialPropertyBlock scratch;
    private float previousShadow=-1,previousLit=-1,previousYaw=999;
    private bool previousOutlines,previousColored,previousOrtho;
    private static RampColor C(float r,float g,float b)=>new RampColor{r=r,g=g,b=b};
    private Renderer Make(PrimitiveType type,string label,Vector3 position,Vector3 scale)
    {
        var obj=GameObject.CreatePrimitive(type);obj.name=label;obj.transform.SetParent(fixture.transform,false);
        obj.transform.localPosition=position;obj.transform.localScale=scale;
        var r=obj.GetComponent<Renderer>();r.sharedMaterial=material;return r;
    }
    private void Start()
    {
        var shader=Shader.Find("Fate/Anime/ProgrammableCel");
        if(shader==null||!shader.isSupported){Debug.LogError("Fate shader unavailable; check URP import");enabled=false;return;}
        fixture=new GameObject("Outline Lab (temporary)");material=new Material(shader);scratch=new MaterialPropertyBlock();
        profile=new AnimeRampProfile{schemaVersion=1,id="fate.outline.lab",version="0.1.0",track="NPR_ARTISTIC",style="ANIME",
            defaultRamp=new RampDefinition{colors=new[]{C(.28f,.19f,.35f),C(.62f,.50f,.67f),C(.93f,.85f,1)},thresholds=new[]{.35f,.65f},softness=new[]{.01f,.01f},antialias=true},materialOverrides=new RampOverride[0]};
        // Near, far and non-uniformly scaled smooth meshes. Far sphere is larger
        // physically so the comparison has approximately similar projected size.
        renderers=new[]{Make(PrimitiveType.Sphere,"Near sphere",new Vector3(-2,0,0),Vector3.one*1.4f),
            Make(PrimitiveType.Sphere,"Far sphere",new Vector3(0,0,3),Vector3.one*2.1f),
            Make(PrimitiveType.Sphere,"Ellipsoid",new Vector3(2,0,0),new Vector3(1.2f,1.8f,.8f))};
        var camObj=new GameObject("Outline Lab Camera");camObj.transform.SetParent(fixture.transform,false);
        camObj.transform.position=new Vector3(0,0,-7);labCamera=camObj.AddComponent<Camera>();
        labCamera.fieldOfView=48;labCamera.orthographicSize=3.5f;labCamera.clearFlags=CameraClearFlags.SolidColor;
        labCamera.backgroundColor=new Color(.12f,.13f,.18f);Refresh();
    }
    private void Refresh()
    {
        var key=Quaternion.Euler(-20,lightYaw,0)*Vector3.back;
        settings.shadowPixels=shadowPixels;settings.litPixels=litPixels;
        settings.shadowColor=colored?new Vector3(.045f,.014f,.09f):Vector3.zero;
        settings.litColor=colored?new Vector3(.18f,.045f,.13f):Vector3.zero;
        foreach(var r in renderers){AnimeRampBinder.Apply(r,0,profile,"Generic","",key);
            if(outlines)AnimeOutlineBinder.Apply(r,0,settings,scratch);else AnimeOutlineBinder.Disable(r,0,scratch);}
        labCamera.orthographic=orthographic;
        previousShadow=shadowPixels;previousLit=litPixels;previousYaw=lightYaw;
        previousOutlines=outlines;previousColored=colored;previousOrtho=orthographic;
    }
    private void Update(){if(fixture!=null&&(previousShadow!=shadowPixels||previousLit!=litPixels||previousYaw!=lightYaw||previousOutlines!=outlines||previousColored!=colored||previousOrtho!=orthographic))Refresh();}
    private void OnGUI()
    {
        if(fixture==null)return;
        GUILayout.BeginArea(new Rect(12,12,320,230),GUI.skin.box);
        GUILayout.Label("Near | Far | Non-uniform scale");GUILayout.Label("Requires Anime Outline Feature in URP Renderer");
        GUILayout.Label("Shadow px: "+shadowPixels.ToString("F1"));shadowPixels=GUILayout.HorizontalSlider(shadowPixels,0,16);
        GUILayout.Label("Lit px: "+litPixels.ToString("F1"));litPixels=GUILayout.HorizontalSlider(litPixels,0,16);
        GUILayout.Label("Key yaw: "+lightYaw.ToString("F0"));lightYaw=GUILayout.HorizontalSlider(lightYaw,-180,180);
        outlines=GUILayout.Toggle(outlines,"Outline on");colored=GUILayout.Toggle(colored,"Colored ink");orthographic=GUILayout.Toggle(orthographic,"Orthographic");
        GUILayout.EndArea();
    }
    private void OnDestroy(){if(fixture!=null)Destroy(fixture);if(material!=null)Destroy(material);}
}
