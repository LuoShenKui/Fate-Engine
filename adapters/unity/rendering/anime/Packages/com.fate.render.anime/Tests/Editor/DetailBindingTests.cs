// SPDX-License-Identifier: MPL-2.0
using System;
using NUnit.Framework;
using UnityEngine;

namespace Fate.Rendering.Anime.Tests
{
    public sealed class DetailBindingTests
    {
        [Test] public void EyeHairSwitchIsIsolatedAndPreservesRamp()
        {
            var shader=Shader.Find("Fate/Anime/ProgrammableCel");Assert.IsNotNull(shader);
            var mat=new Material(shader);var a=GameObject.CreatePrimitive(PrimitiveType.Quad);var b=GameObject.CreatePrimitive(PrimitiveType.Quad);
            var map=new Texture2D(2,2,TextureFormat.RGBA32,false,true);
            try
            {
                var ar=a.GetComponent<Renderer>();var br=b.GetComponent<Renderer>();ar.sharedMaterial=mat;br.sharedMaterial=mat;
                var block=new MaterialPropertyBlock();block.SetFloat("_FateRampCount",3);block.SetFloat("_FateFaceEnabled",1);ar.SetPropertyBlock(block,0);
                AnimeDetailBinder.ApplyEye(ar,0,new AnimeEyeSettings {mask=map});ar.GetPropertyBlock(block,0);
                Assert.AreEqual(1f,block.GetFloat("_FateDetailMode"));Assert.AreEqual(0f,block.GetFloat("_FateFaceEnabled"));Assert.AreEqual(3f,block.GetFloat("_FateRampCount"));
                br.GetPropertyBlock(block,0);Assert.AreEqual(0f,block.GetFloat("_FateDetailMode"));Assert.AreEqual(0f,mat.GetFloat("_FateDetailMode"));
                var invalid=new AnimeHairSettings {flowMask=map};invalid.primary.width=0;
                Assert.Throws<ArgumentException>(()=>AnimeDetailBinder.ApplyHair(ar,0,invalid));ar.GetPropertyBlock(block,0);Assert.AreEqual(1f,block.GetFloat("_FateDetailMode"));
                AnimeDetailBinder.ApplyHair(ar,0,new AnimeHairSettings {flowMask=map});ar.GetPropertyBlock(block,0);Assert.AreEqual(2f,block.GetFloat("_FateDetailMode"));
                AnimeFaceBinder.Apply(ar,0,a.transform,new AnimeFaceSettings {thresholdMap=map});ar.GetPropertyBlock(block,0);Assert.AreEqual(0f,block.GetFloat("_FateDetailMode"));Assert.AreEqual(1f,block.GetFloat("_FateFaceEnabled"));
                AnimeDetailBinder.ApplyEye(ar,0,new AnimeEyeSettings {mask=map});AnimeDetailBinder.Disable(ar,0);ar.GetPropertyBlock(block,0);
                Assert.AreEqual(0f,block.GetFloat("_FateDetailMode"));Assert.AreEqual(3f,block.GetFloat("_FateRampCount"));
            }
            finally {UnityEngine.Object.DestroyImmediate(a);UnityEngine.Object.DestroyImmediate(b);UnityEngine.Object.DestroyImmediate(mat);UnityEngine.Object.DestroyImmediate(map);}
        }
        [Test] public void RejectNonFiniteAndInvalidSettings()
        {
            var map=new Texture2D(1,1);
            try
            {
                var eye=new AnimeEyeSettings {mask=map};eye.Validate();eye.irisFloor=float.NaN;Assert.Throws<ArgumentException>(()=>eye.Validate());
                var hair=new AnimeHairSettings {flowMask=map};hair.Validate();hair.secondary.color=new Vector3(0,float.PositiveInfinity,0);Assert.Throws<ArgumentException>(()=>hair.Validate());
            }
            finally {UnityEngine.Object.DestroyImmediate(map);}
        }
        [Test] public void RampSemanticSwitchDisablesStaleDetail()
        {
            var shader=Shader.Find("Fate/Anime/ProgrammableCel");Assert.IsNotNull(shader);
            var mat=new Material(shader);var go=GameObject.CreatePrimitive(PrimitiveType.Quad);var map=new Texture2D(1,1);
            try
            {
                var r=go.GetComponent<Renderer>();r.sharedMaterial=mat;
                var p=new AnimeRampProfile {schemaVersion=1,id="fate.detail.test",version="0.1.0",track="NPR_ARTISTIC",style="ANIME",materialOverrides=new RampOverride[0],defaultRamp=new RampDefinition {colors=new[]{new RampColor {r=1,g=1,b=1}},thresholds=new float[0],softness=new float[0]}};
                AnimeRampBinder.Apply(r,0,p,"Eye","",Vector3.forward);AnimeDetailBinder.ApplyEye(r,0,new AnimeEyeSettings {mask=map});
                var block=new MaterialPropertyBlock();AnimeRampBinder.Apply(r,0,p,"Eye","",Vector3.right);r.GetPropertyBlock(block,0);Assert.AreEqual(1f,block.GetFloat("_FateDetailMode"));
                AnimeRampBinder.Apply(r,0,p,"Cloth","",Vector3.right);r.GetPropertyBlock(block,0);Assert.AreEqual(0f,block.GetFloat("_FateDetailMode"));
            }
            finally {UnityEngine.Object.DestroyImmediate(go);UnityEngine.Object.DestroyImmediate(mat);UnityEngine.Object.DestroyImmediate(map);}
        }
    }
}
