// SPDX-License-Identifier: MPL-2.0
using System;
using System.Linq;
using UnityEngine;
using Fate.Rendering.Anime;

// Procedural A/B fixture: three identical meshes share a material but have independent slot properties.
// Drag the four sample JSON TextAssets into profiles, or use the Resources shipped with this sample.
public sealed class LightingLab : MonoBehaviour
{
    public TextAsset[] profiles;
    private GameObject fixture;
    private Material material;
    private Renderer[] subjects;
    private int choice,previous=-1;
    private bool fill=true,rim=true,environment=true,prevFill,prevRim,prevEnvironment;
    private string[] names;
    private static RampColor C(float r,float g,float b)=>new RampColor{r=r,g=g,b=b};
    private void Start()
    {
        if(profiles==null||profiles.Length==0)profiles=Resources.LoadAll<TextAsset>("FateLightingLab").OrderBy(t=>t.name,StringComparer.Ordinal).ToArray();
        if(profiles.Length==0){Debug.LogError("No Fate Lighting Lab presets");enabled=false;return;}
        foreach(var t in profiles)AnimeLightingProfile.Parse(t.text);names=profiles.Select(t=>t.name).ToArray();
        var shader=Shader.Find("Fate/Anime/ProgrammableCel");if(shader==null||!shader.isSupported){Debug.LogError("Missing or unsupported Fate shader");enabled=false;return;}
        fixture=new GameObject("Fate Lighting Lab (temporary)");material=new Material(shader);
        var ramp=new AnimeRampProfile{schemaVersion=1,id="fate.lighting.lab",version="0.1.0",track="NPR_ARTISTIC",style="ANIME",
            defaultRamp=new RampDefinition{colors=new[]{C(.25f,.23f,.35f),C(.6f,.58f,.69f),C(.95f,.91f,.85f)},thresholds=new[]{.35f,.7f},softness=new[]{.015f,.015f},antialias=true},materialOverrides=new RampOverride[0]};
        subjects=new Renderer[3];
        for(int i=0;i<3;i++){
            var o=GameObject.CreatePrimitive(PrimitiveType.Sphere);o.name=new[]{"Legacy ramp","Scene light","Character light"}[i];
            o.transform.SetParent(fixture.transform,false);o.transform.localPosition=new Vector3((i-1)*-1.6f,0,0);o.transform.localScale=Vector3.one*1.4f;
            subjects[i]=o.GetComponent<Renderer>();subjects[i].sharedMaterial=material;
            AnimeRampBinder.Apply(subjects[i],0,ramp,"Skin","",new Vector3(-.55f,.6f,1));
        }
        var c=new GameObject("Lighting Lab Camera");c.transform.SetParent(fixture.transform,false);c.transform.position=new Vector3(0,0,7);c.transform.rotation=Quaternion.Euler(0,180,0);
        var camera=c.AddComponent<Camera>();camera.orthographic=true;camera.orthographicSize=2.8f;camera.clearFlags=CameraClearFlags.SolidColor;camera.backgroundColor=new Color(.07f,.08f,.12f);
        Refresh();
    }
    private void Refresh()
    {
        // Parse fresh copies so temporary toggles never mutate preset assets or cached source data.
        var p=AnimeLightingProfile.Parse(profiles[choice].text);
        foreach(var r in new[]{p.scene,p.character})if(r!=null){if(!fill)r.fill.strength=0;if(!rim)r.rim.strength=0;if(!environment)r.environmentWeight=0;}
        AnimeLightingBinder.Disable(subjects[0],0);AnimeLightingBinder.Apply(subjects[1],0,p,false,"Skin");AnimeLightingBinder.Apply(subjects[2],0,p,true,"Skin");
        previous=choice;prevFill=fill;prevRim=rim;prevEnvironment=environment;
    }
    private void Update(){if(fixture!=null&&(previous!=choice||prevFill!=fill||prevRim!=rim||prevEnvironment!=environment))Refresh();}
    private void OnGUI(){if(fixture==null)return;GUILayout.BeginArea(new Rect(12,12,420,200),GUI.skin.box);
        GUILayout.Label("Left: legacy | Center: scene | Right: character");choice=GUILayout.SelectionGrid(choice,names,2);
        fill=GUILayout.Toggle(fill,"Fill");rim=GUILayout.Toggle(rim,"Rim");environment=GUILayout.Toggle(environment,"Environment tint");GUILayout.EndArea();}
    private void OnDestroy(){if(fixture!=null)Destroy(fixture);if(material!=null)Destroy(material);}
}
