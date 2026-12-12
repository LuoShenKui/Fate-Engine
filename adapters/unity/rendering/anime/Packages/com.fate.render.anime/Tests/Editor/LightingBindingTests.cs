// SPDX-License-Identifier: MPL-2.0
using System;
using NUnit.Framework;
using UnityEngine;
namespace Fate.Rendering.Anime.Tests
{
    public sealed class LightingBindingTests
    {
        private static AnimeLightingProfile Profile()=>new AnimeLightingProfile {
            schemaVersion=1,id="fate.test.light",track="NPR_ARTISTIC",style="ANIME",
            scene=new AnimeLightingRig {key=new AnimeArtLight {direction=Vector3.forward}},
            character=new AnimeLightingRig {key=new AnimeArtLight {direction=Vector3.right}},
            defaultResponse=new AnimeLightResponse(),materialOverrides=new[]{
                new AnimeLightOverride {semantic="Skin",region="",response=new AnimeLightResponse {fill=.5f}},
                new AnimeLightOverride {semantic="Skin",region="Face",response=new AnimeLightResponse {fill=.2f}}}};
        [Test] public void ExplicitRigSelectionAndSemanticFallback()
        {
            var p=Profile();Assert.AreEqual(Vector3.forward,p.ResolveRig(false).key.direction);
            Assert.AreEqual(Vector3.right,p.ResolveRig(true).key.direction);
            Assert.AreEqual(.2f,p.ResolveResponse("Skin","Face").fill);
            Assert.AreEqual(.5f,p.ResolveResponse("Skin").fill);
            Assert.AreEqual(1f,p.ResolveResponse("Hair").fill);
            p.character=null;Assert.AreSame(p.scene,p.ResolveRig(true));
            Assert.Throws<ArgumentException>(()=>p.ResolveResponse("Hair","Face"));
        }
        [Test] public void LightingOwnsOnlyItsFieldsAndDisablesCleanly()
        {
            var shader=Shader.Find("Fate/Anime/ProgrammableCel");Assert.IsNotNull(shader);
            var a=GameObject.CreatePrimitive(PrimitiveType.Sphere);var b=GameObject.CreatePrimitive(PrimitiveType.Sphere);
            var mat=new Material(shader);
            try{
                var ar=a.GetComponent<Renderer>();var br=b.GetComponent<Renderer>();ar.sharedMaterial=mat;br.sharedMaterial=mat;
                var block=new MaterialPropertyBlock();block.SetFloat("_FateRampCount",3);block.SetVector("_FateKeyDirectionWS",new Vector4(0,1,0,0));
                block.SetFloat("_FateDetailMode",2);block.SetVector("_FateOutlineParams",new Vector4(3,1,0,1));ar.SetPropertyBlock(block,0);
                var p=Profile();AnimeLightingBinder.Apply(ar,0,p,true,"Skin","Face");ar.GetPropertyBlock(block,0);
                Assert.AreEqual(1f,block.GetFloat("_FateArtEnabled"));Assert.AreEqual(1f,block.GetVector("_FateArtKeyDir").x);
                Assert.AreEqual(.2f,block.GetVector("_FateArtResponse").y);Assert.AreEqual(3f,block.GetFloat("_FateRampCount"));
                Assert.AreEqual(1f,block.GetVector("_FateKeyDirectionWS").y);Assert.AreEqual(2f,block.GetFloat("_FateDetailMode"));
                Assert.AreEqual(3f,block.GetVector("_FateOutlineParams").x);
                br.GetPropertyBlock(block,0);Assert.AreEqual(0f,block.GetFloat("_FateArtEnabled"));Assert.AreEqual(0f,mat.GetFloat("_FateArtEnabled"));
                p.scene.key.direction=Vector3.zero;Assert.Throws<ArgumentException>(()=>AnimeLightingBinder.Apply(ar,0,p,false,"Generic"));
                ar.GetPropertyBlock(block,0);Assert.AreEqual(1f,block.GetFloat("_FateArtEnabled"));
                AnimeLightingBinder.Disable(ar,0);ar.GetPropertyBlock(block,0);Assert.AreEqual(0f,block.GetFloat("_FateArtEnabled"));
                Assert.AreEqual(1f,block.GetVector("_FateKeyDirectionWS").y);Assert.AreEqual(3f,block.GetFloat("_FateRampCount"));
            }finally{UnityEngine.Object.DestroyImmediate(a);UnityEngine.Object.DestroyImmediate(b);UnityEngine.Object.DestroyImmediate(mat);}
        }
    }
}
