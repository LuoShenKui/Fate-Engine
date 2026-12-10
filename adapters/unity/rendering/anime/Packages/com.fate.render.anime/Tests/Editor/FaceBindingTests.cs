// SPDX-License-Identifier: MPL-2.0
using System;
using NUnit.Framework;
using UnityEngine;

namespace Fate.Rendering.Anime.Tests
{
    public sealed class FaceBindingTests
    {
        [Test] public void FaceSlotPreservesRampAndSharedMaterial()
        {
            var shader=Shader.Find("Fate/Anime/ProgrammableCel");
            Assert.IsNotNull(shader);
            var mat=new Material(shader);
            var a=GameObject.CreatePrimitive(PrimitiveType.Quad);
            var b=GameObject.CreatePrimitive(PrimitiveType.Quad);
            var texture=new Texture2D(2,2,TextureFormat.RGBA32,false,true);
            try
            {
                var ar=a.GetComponent<Renderer>(); var br=b.GetComponent<Renderer>();
                ar.sharedMaterial=mat; br.sharedMaterial=mat;
                var block=new MaterialPropertyBlock(); block.SetFloat("_FateRampCount",3); ar.SetPropertyBlock(block,0);
                a.transform.rotation=Quaternion.Euler(0,90,0);
                a.transform.localScale=new Vector3(2,3,4);
                var settings=new AnimeFaceSettings {thresholdMap=texture};
                AnimeFaceBinder.Apply(ar,0,a.transform,settings);
                ar.GetPropertyBlock(block,0);
                Assert.AreEqual(1f,block.GetFloat("_FateFaceEnabled"));
                Assert.AreEqual(3f,block.GetFloat("_FateRampCount"));
                Assert.AreEqual(1f,block.GetVector("_FateFaceForwardWS").x,1e-5f);
                Assert.AreEqual(-1f,block.GetVector("_FateFaceRightWS").z,1e-5f);
                Assert.AreEqual(0f,mat.GetFloat("_FateFaceEnabled"));
                br.GetPropertyBlock(block,0); Assert.AreEqual(0f,block.GetFloat("_FateFaceEnabled"));
                settings.litCoordinate=0; // Invalid data must leave prior valid state untouched.
                Assert.Throws<ArgumentException>(()=>AnimeFaceBinder.Apply(ar,0,a.transform,settings));
                ar.GetPropertyBlock(block,0); Assert.AreEqual(1f,block.GetFloat("_FateFaceEnabled"));
                AnimeFaceBinder.Disable(ar,0);
                ar.GetPropertyBlock(block,0); Assert.AreEqual(0f,block.GetFloat("_FateFaceEnabled"));
                Assert.AreEqual(3f,block.GetFloat("_FateRampCount"));
            }
            finally { UnityEngine.Object.DestroyImmediate(a); UnityEngine.Object.DestroyImmediate(b); UnityEngine.Object.DestroyImmediate(mat); UnityEngine.Object.DestroyImmediate(texture); }
        }
        [Test] public void RejectInvalidParameters()
        {
            var t=new Texture2D(1,1);
            try
            {
                var s=new AnimeFaceSettings {thresholdMap=t}; s.Validate();
                s.seamWidth=0; Assert.Throws<ArgumentException>(()=>s.Validate());
                s.seamWidth=0.1f; s.softness=float.NaN; Assert.Throws<ArgumentException>(()=>s.Validate());
                s.softness=0; s.thresholdMap=null; Assert.Throws<ArgumentException>(()=>s.Validate());
            }
            finally { UnityEngine.Object.DestroyImmediate(t); }
        }
    }
}
