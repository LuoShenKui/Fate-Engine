// SPDX-License-Identifier: MPL-2.0
using UnityEngine;
using Fate.Rendering.Anime;

// Diagnostic fixture: two pairs of identical meshes, each pair toggles only the specialized branch.
// Created in Play Mode; all resources belong to the fixture and are released when it is destroyed.
public sealed class CharacterDetailLab : MonoBehaviour
{
    [Range(-85,85)] public float lightYaw=35;
    [Range(-40,40)] public float viewYaw=0;
    public bool eyeDetail=true, hairDetail=true;
    [Range(0,1)] public float irisFloor=0.65f;
    [Range(-1,1)] public float hairCenter=0;
    private GameObject root;
    private Material eyeMaterial,hairMaterial;
    private Texture2D eyeBase,eyeMask,hairMask;
    private Mesh eyeMesh,hairMesh;
    private Renderer eyeA,eyeB,hairA,hairB;
    private Camera labCamera;
    private AnimeRampProfile profile;
    private AnimeEyeSettings eye;
    private AnimeHairSettings hair;
    private float oldLight=float.NaN,oldView,oldFloor,oldCenter;
    private bool oldEye,oldHair;
    private static RampColor C(float r,float g,float b) => new RampColor {r=r,g=g,b=b};
    // Explicit linear data maps: no external assets or model licensing dependencies.
    private static Texture2D Map(int kind)
    {
        const int n=128;
        var t=new Texture2D(n,n,TextureFormat.RGBA32,false,true) {wrapMode=TextureWrapMode.Clamp,filterMode=FilterMode.Bilinear};
        var pixels=new Color[n*n];
        for(int y=0;y<n;y++)for(int x=0;x<n;x++)
        {
            float u=(x+0.5f)/n,v=(y+0.5f)/n,dx=(u-0.5f)*2,dy=(v-0.5f)*2;
            float iris=1-Mathf.SmoothStep(0,1,Mathf.Clamp01((dx*dx+dy*dy-0.43f)/0.04f));
            float pupil=1-Mathf.SmoothStep(0,1,Mathf.Clamp01((dx*dx+dy*dy-0.07f)/0.02f));
            float gx=(u-0.39f)/0.075f,gy=(v-0.67f)/0.09f;
            float glint=1-Mathf.SmoothStep(0,1,Mathf.Clamp01((gx*gx+gy*gy-0.7f)/0.3f));
            if(kind==0) pixels[y*n+x]=Color.Lerp(Color.Lerp(new Color(0.82f,0.83f,0.91f),new Color(0.055f,0.21f,0.54f),iris),new Color(0.012f,0.018f,0.045f),pupil);
            else if(kind==1) pixels[y*n+x]=new Color(iris*(1-pupil),glint,Mathf.Clamp01(-dy*1.7f)*(1-pupil),1);
            else
            {
                // Flow direction varies by UV; B/A separately gate the two designed streaks.
                float a=0.55f*Mathf.Sin(v*6.2831853f);
                float mask=0.3f+0.7f*Mathf.Pow(0.5f+0.5f*Mathf.Sin(v*50f+u*5f),2);
                pixels[y*n+x]=new Color(0.5f+0.5f*Mathf.Cos(a),0.5f+0.5f*Mathf.Sin(a),mask,1-mask*0.5f);
            }
        }
        t.SetPixels(pixels);t.Apply(false,true);return t;
    }
    // Explicit tangent basis: bend the hair card into a cylindrical strip. Flat eye card has identical UV basis.
    private static Mesh Strip(bool curved)
    {
        const int n=40;
        var v=new Vector3[(n+1)*2];var normals=new Vector3[v.Length];var tangents=new Vector4[v.Length];var uv=new Vector2[v.Length];var triangles=new int[n*6];
        for(int i=0;i<=n;i++)
        {
            float u=(float)i/n,a=(u-0.5f)*1.9f;
            for(int j=0;j<2;j++)
            {
                int k=i*2+j;
                v[k]=new Vector3(curved?Mathf.Sin(a):2*u-1,2*j-1,curved?Mathf.Cos(a)-1:0);
                normals[k]=curved?new Vector3(Mathf.Sin(a),0,Mathf.Cos(a)):Vector3.forward;
                tangents[k]=curved?new Vector4(Mathf.Cos(a),0,-Mathf.Sin(a),1):new Vector4(1,0,0,1);
                uv[k]=new Vector2(u,j);
            }
            if(i<n){int k=i*2,t=i*6;triangles[t]=k;triangles[t+1]=k+3;triangles[t+2]=k+1;triangles[t+3]=k;triangles[t+4]=k+2;triangles[t+5]=k+3;}
        }
        var mesh=new Mesh {name=curved?"Fate hair strip":"Fate eye card"};
        mesh.vertices=v;mesh.normals=normals;mesh.tangents=tangents;mesh.uv=uv;mesh.triangles=triangles;mesh.RecalculateBounds();return mesh;
    }
    private Renderer Card(string label,Mesh mesh,Material material,float x,float y)
    {
        var o=new GameObject(label);o.transform.SetParent(root.transform,false);o.transform.localPosition=new Vector3(x,y,0);
        o.AddComponent<MeshFilter>().sharedMesh=mesh;var r=o.AddComponent<MeshRenderer>();r.sharedMaterial=material;return r;
    }
    private void Start()
    {
        var shader=Shader.Find("Fate/Anime/ProgrammableCel");
        if(shader==null || !shader.isSupported){Debug.LogError("Fate shader missing or unsupported; check URP");enabled=false;return;}
        root=new GameObject("Fate Character Detail Lab (temporary)");
        eyeBase=Map(0);eyeMask=Map(1);hairMask=Map(2);eyeMesh=Strip(false);hairMesh=Strip(true);
        eyeMaterial=new Material(shader);eyeMaterial.SetTexture("_BaseMap",eyeBase);
        hairMaterial=new Material(shader);hairMaterial.SetColor("_BaseColor",new Color(0.17f,0.09f,0.28f,1));
        // Screen left is +X because the camera observes from +Z.
        eyeA=Card("Eye specialized",eyeMesh,eyeMaterial,1.2f,1.15f);eyeB=Card("Eye ramp only",eyeMesh,eyeMaterial,-1.2f,1.15f);
        hairA=Card("Hair specialized",hairMesh,hairMaterial,1.2f,-1.15f);hairB=Card("Hair ramp only",hairMesh,hairMaterial,-1.2f,-1.15f);
        profile=new AnimeRampProfile {schemaVersion=1,id="fate.detail.lab",version="0.1.0",track="NPR_ARTISTIC",style="ANIME",materialOverrides=new RampOverride[0],
            defaultRamp=new RampDefinition {colors=new[]{C(0.16f,0.19f,0.32f),C(0.6f,0.65f,0.8f),C(1,1,1)},thresholds=new[]{0.45f,0.78f},softness=new[]{0.01f,0.01f},antialias=true}};
        eye=new AnimeEyeSettings {mask=eyeMask};hair=new AnimeHairSettings {flowMask=hairMask};
        hair.primary.color=new Vector3(0.36f,0.19f,0.5f);hair.secondary.color=new Vector3(0.75f,0.45f,0.8f);
        var cam=new GameObject("Detail Lab Camera");cam.transform.SetParent(root.transform,false);labCamera=cam.AddComponent<Camera>();
        labCamera.orthographic=true;labCamera.orthographicSize=3.1f;labCamera.clearFlags=CameraClearFlags.SolidColor;labCamera.backgroundColor=new Color(0.04f,0.05f,0.08f);
        Refresh();
    }
    private void Refresh()
    {
        var direction=Quaternion.Euler(0,lightYaw,0)*Vector3.forward;
        labCamera.transform.position=Quaternion.Euler(0,viewYaw,0)*new Vector3(0,0,9);labCamera.transform.LookAt(Vector3.zero);
        AnimeRampBinder.Apply(eyeA,0,profile,"Eye","",direction);AnimeRampBinder.Apply(eyeB,0,profile,"Eye","",direction);
        AnimeRampBinder.Apply(hairA,0,profile,"Hair","",direction);AnimeRampBinder.Apply(hairB,0,profile,"Hair","",direction);
        eye.irisFloor=irisFloor;hair.primary.center=hairCenter;
        if(eyeDetail)AnimeDetailBinder.ApplyEye(eyeA,0,eye);else AnimeDetailBinder.Disable(eyeA,0);
        if(hairDetail)AnimeDetailBinder.ApplyHair(hairA,0,hair);else AnimeDetailBinder.Disable(hairA,0);
        oldLight=lightYaw;oldView=viewYaw;oldFloor=irisFloor;oldCenter=hairCenter;oldEye=eyeDetail;oldHair=hairDetail;
    }
    private void Update()
    {
        if(root!=null && (oldLight!=lightYaw || oldView!=viewYaw || oldFloor!=irisFloor || oldCenter!=hairCenter || oldEye!=eyeDetail || oldHair!=hairDetail)) Refresh();
    }
    private void OnGUI()
    {
        if(root==null)return;
        GUILayout.BeginArea(new Rect(8,8,245,220),GUI.skin.box);
        GUILayout.Label("Top: iris | Bottom: hair");GUILayout.Label("Left: detail | Right: ramp only");
        GUILayout.Label("Light yaw "+lightYaw.ToString("F0"));lightYaw=GUILayout.HorizontalSlider(lightYaw,-85,85);
        GUILayout.Label("View yaw "+viewYaw.ToString("F0"));viewYaw=GUILayout.HorizontalSlider(viewYaw,-40,40);
        GUILayout.Label("Iris floor "+irisFloor.ToString("F2"));irisFloor=GUILayout.HorizontalSlider(irisFloor,0,1);
        GUILayout.Label("Hair band center "+hairCenter.ToString("F2"));hairCenter=GUILayout.HorizontalSlider(hairCenter,-1,1);
        eyeDetail=GUILayout.Toggle(eyeDetail,"Eye detail");hairDetail=GUILayout.Toggle(hairDetail,"Hair detail");GUILayout.EndArea();
    }
    private void OnDestroy()
    {
        if(root!=null)Destroy(root);if(eyeMaterial!=null)Destroy(eyeMaterial);if(hairMaterial!=null)Destroy(hairMaterial);
        if(eyeBase!=null)Destroy(eyeBase);if(eyeMask!=null)Destroy(eyeMask);if(hairMask!=null)Destroy(hairMask);
        if(eyeMesh!=null)Destroy(eyeMesh);if(hairMesh!=null)Destroy(hairMesh);
    }
}
