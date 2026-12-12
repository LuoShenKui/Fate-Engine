#if UNITY_STANDALONE_OSX && !UNITY_EDITOR
using System;
using System.IO;
using System.Collections;
using System.Runtime.InteropServices;
using FateDemo.DOTS;
using Unity.Entities;

using UnityEngine;
using I = System.IntPtr;
// macOS test player only. Events stay in this process. Never write ECS state.
public sealed class RoomInputCheck : MonoBehaviour
{
    const string Obj = "/usr/lib/libobjc.A.dylib";
    [DllImport(Obj)] static extern I objc_getClass(string name);
    [DllImport(Obj)] static extern I sel_registerName(string name);
    [DllImport(Obj,EntryPoint="objc_msgSend")] static extern I Send(I target,I sel);
    [DllImport(Obj,EntryPoint="objc_msgSend")] static extern I Str(I target,I sel,string value);
    [DllImport(Obj,EntryPoint="objc_msgSend")] static extern void Post(I target,I sel,I evt,byte first);
    [StructLayout(LayoutKind.Sequential)] struct Point {public double x,y;}
    [DllImport(Obj,EntryPoint="objc_msgSend")] static extern I Key(I target,I sel,long type,Point point,long modifiers,double time,I window,I context,I chars,I raw,byte repeat,ushort code);
    static I S(string name)=>sel_registerName(name);
    static void Press(string name,ushort code,bool down)
    {
        var app=Send(objc_getClass("NSApplication"),S("sharedApplication"));
        var win=Send(app,S("keyWindow"));
        if(win==I.Zero) win=Send(app,S("mainWindow"));
        if(win==I.Zero) win=Send(Send(app,S("orderedWindows")),S("firstObject"));
        if(win==I.Zero) win=Send(Send(app,S("windows")),S("firstObject"));
        if(win==I.Zero) throw new Exception("No player window");
        Debug.Log("Window id " + Send(win,S("windowNumber")));
        var ch=Str(objc_getClass("NSString"),S("stringWithUTF8String:"),name);
        var evt=Key(objc_getClass("NSEvent"),S("keyEventWithType:location:modifierFlags:timestamp:windowNumber:context:characters:charactersIgnoringModifiers:isARepeat:keyCode:"),down?10:11,new Point(),0,Time.realtimeSinceStartupAsDouble,Send(win,S("windowNumber")),I.Zero,ch,ch,0,code);
        Post(app,S("postEvent:atStart:"),evt,0);
        Debug.Log($"Local NSEvent {name} {down} {Time.frameCount}");
    }
    [RuntimeInitializeOnLoadMethod] static void Init()=>new GameObject("InputCheck").AddComponent<RoomInputCheck>();
    string dest;
    EntityManager em;
    Entity actor,prop;
    RoomFidelity f;
    Entity One<T>() where T:unmanaged,IComponentData { using var q=em.CreateEntityQuery(ComponentType.ReadOnly<T>());return q.GetSingletonEntity(); }
    CharacterFoundationActor Actor=>em.GetComponentData<CharacterFoundationActor>(actor);
    CharacterFoundationProp Prop=>em.GetComponentData<CharacterFoundationProp>(prop);
    void Snapshot(string name)
    {
        var camera = Camera.main;
        Debug.Log($"View {name} {camera.transform.position:F5} {camera.transform.rotation:F5} fov={camera.fieldOfView}");
        var t=new Texture2D(Screen.width,Screen.height,TextureFormat.RGB24,false);
        t.ReadPixels(new Rect(0,0,Screen.width,Screen.height),0,0);
        File.WriteAllBytes(dest+"-"+name+".rgb",t.GetRawTextureData());
        Destroy(t);
        Debug.Log($"Sample {name} {Screen.width}x{Screen.height} profile={f.ActiveId} frame={Time.frameCount} actor={JsonUtility.ToJson(Actor)} prop={JsonUtility.ToJson(Prop)} heldMatch={Actor.HeldProp==prop} skins={FindObjectsByType<SkinnedMeshRenderer>(FindObjectsSortMode.None).Length}");
    }
    IEnumerator Tap(string name, ushort code)
    {
        Press(name, code, true);
        yield return null;
        Press(name, code, false);
        yield return null;
        yield return new WaitForEndOfFrame();
    }

    IEnumerator Start(){
        dest=Environment.GetEnvironmentVariable("ROOM_TEST");
        if(string.IsNullOrEmpty(dest))yield break;
        Application.runInBackground=true;
        yield return new WaitForSecondsRealtime(1);
        em=World.DefaultGameObjectInjectionWorld.EntityManager;
        actor=One<CharacterFoundationActor>(); prop=One<CharacterFoundationProp>(); f=FindAnyObjectByType<RoomFidelity>();
        var end=new WaitForEndOfFrame();
        yield return end;Snapshot("recipe");
        if(Actor.HasProp!=0||Prop.IsHeld!=0||f.Source!="recipe.params.fidelity_profile"){Application.Quit(2);yield break;}
        bool standard=dest.EndsWith("standard");
        yield return Tap("c", 8);
        Snapshot("cel");
        yield return Tap("v", 9);
        Snapshot("control");
        yield return Tap("v", 9);
        Snapshot("restored");
        yield return Tap("c", 8);
        Snapshot("overview");
        yield return Tap("c", 8);
        if(standard) yield return Tap("v", 9);
        yield return end;Snapshot("start");
        if(f.ActiveId!=(standard?"standard":"fate.anime.programmable-cel@0.1.0")){Application.Quit(3);yield break;}
        Press("w",13,true);Press("d",2,true);
        float until=Time.realtimeSinceStartup+5;
        while(Actor.Position.x<1.53f && Time.realtimeSinceStartup<until)yield return null;
        Press("w",13,false);Press("d",2,false);
        yield return null;yield return end;Snapshot("near");
        if(Actor.Position.x<1.5f||Actor.HasProp!=0){Application.Quit(4);yield break;}
        Press("f",3,true);yield return null;Press("f",3,false);
        yield return null;yield return end;Snapshot("pickup");
        Application.Quit(Actor.HasProp==1&&Prop.IsHeld==1&&Actor.HeldProp==prop?0:5);
    }
    void Update(){if(!string.IsNullOrEmpty(dest)&&Time.realtimeSinceStartup>18)Application.Quit(9);}
}
#endif
