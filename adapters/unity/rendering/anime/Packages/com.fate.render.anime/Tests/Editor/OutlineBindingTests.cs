// SPDX-License-Identifier: MPL-2.0
using System;
using NUnit.Framework;
using UnityEngine;

namespace Fate.Rendering.Anime.Tests
{
    public sealed class OutlineBindingTests
    {
        [Test] public void OutlineSlotIsolationAndDisable()
        {
            var shader=Shader.Find("Fate/Anime/ProgrammableCel"); Assert.IsNotNull(shader);
            var mat=new Material(shader);var a=GameObject.CreatePrimitive(PrimitiveType.Sphere);var b=GameObject.CreatePrimitive(PrimitiveType.Sphere);
            try {
                var ar=a.GetComponent<Renderer>();var br=b.GetComponent<Renderer>();
                ar.sharedMaterials=new[]{mat,mat};br.sharedMaterial=mat;
                var block=new MaterialPropertyBlock();block.SetFloat("_FateRampCount",3);block.SetFloat("_FateDetailMode",2);ar.SetPropertyBlock(block,0);
                var settings=new AnimeOutlineSettings {shadowPixels=4,litPixels=1,useVertexAlpha=true};
                AnimeOutlineBinder.Apply(ar,0,settings);
                ar.GetPropertyBlock(block,0);Assert.AreEqual(new Vector4(4,1,1,1),block.GetVector("_FateOutlineParams"));
                Assert.AreEqual(3,block.GetFloat("_FateRampCount"));Assert.AreEqual(2,block.GetFloat("_FateDetailMode"));
                ar.GetPropertyBlock(block,1);Assert.AreEqual(Vector4.zero,block.GetVector("_FateOutlineParams"));
                br.GetPropertyBlock(block,0);Assert.AreEqual(Vector4.zero,block.GetVector("_FateOutlineParams"));
                Assert.AreEqual(Vector4.zero,mat.GetVector("_FateOutlineParams"));
                settings.shadowPixels=float.NaN;Assert.Throws<ArgumentException>(()=>AnimeOutlineBinder.Apply(ar,0,settings));
                ar.GetPropertyBlock(block,0);Assert.AreEqual(new Vector4(4,1,1,1),block.GetVector("_FateOutlineParams"));
                AnimeOutlineBinder.Disable(ar,0);ar.GetPropertyBlock(block,0);Assert.AreEqual(Vector4.zero,block.GetVector("_FateOutlineParams"));
                Assert.AreEqual(3,block.GetFloat("_FateRampCount"));Assert.AreEqual(2,block.GetFloat("_FateDetailMode"));
            } finally { UnityEngine.Object.DestroyImmediate(a);UnityEngine.Object.DestroyImmediate(b);UnityEngine.Object.DestroyImmediate(mat); }
        }
        [Test] public void RejectOutOfRangeAndNonfiniteSettings()
        {
            var s=new AnimeOutlineSettings();s.Validate();
            s.litPixels=17;Assert.Throws<ArgumentException>(()=>s.Validate());s.litPixels=1;
            s.shadowColor=new Vector3(0,float.PositiveInfinity,0);Assert.Throws<ArgumentException>(()=>s.Validate());
        }
    }
}
