// SPDX-License-Identifier: MPL-2.0
using System;
using NUnit.Framework;
using UnityEngine;

namespace Fate.Rendering.Anime.Tests
{
    public sealed class RampBindingTests
    {
        // 构造最小合法 Profile，不依赖外部角色或场景。
        private static RampDefinition Ramp(float value) => new RampDefinition
        {
            colors = new[] { new RampColor { r=value,g=value,b=value } },
            thresholds = new float[0], softness = new float[0], antialias=false
        };
        private static AnimeRampProfile Profile(float value) => new AnimeRampProfile
        {
            schemaVersion=1, id="fate.test", version="0.1.0", track="NPR_ARTISTIC", style="ANIME",
            defaultRamp=Ramp(value), materialOverrides=new RampOverride[0]
        };
        [Test] public void SemanticFallbackAndOverride()
        {
            var p=Profile(0.2f);
            p.materialOverrides=new[] {
                new RampOverride {semantic="Skin",region="",ramp=Ramp(0.4f)},
                new RampOverride {semantic="Skin",region="Face",ramp=Ramp(0.8f)}
            };
            Assert.AreEqual(0.8f,p.Resolve("Skin","Face").colors[0].r);
            Assert.AreEqual(0.4f,p.Resolve("Skin").colors[0].r);
            Assert.AreEqual(0.2f,p.Resolve("Metal").colors[0].r);
            Assert.Throws<ArgumentException>(()=>p.Resolve("Hair","Face"));
        }
        [Test] public void ExplicitArtistRegionAndFallback()
        {
            var p=Profile(.2f);
            p.materialOverrides=new[] {
                new RampOverride {semantic="Cloth",region="",ramp=Ramp(.4f)},
                new RampOverride {semantic="Cloth",region="Artist.DarkFabric",ramp=Ramp(.8f)}
            };
            Assert.AreEqual(.8f,p.Resolve("Cloth","Artist.DarkFabric").colors[0].r);
            Assert.AreEqual(.4f,p.Resolve("Cloth","Artist.Other").colors[0].r);
            Assert.AreEqual(.2f,p.Resolve("Skin","Artist.DarkFabric").colors[0].r);
            foreach(var bad in new[]{"Artist.","Artist.1fabric","Artist.Dark/Fabric","Artist.Dark\n","Artist.暗布","artist.DarkFabric","Artist."+new string('A',25)})
                Assert.Throws<ArgumentException>(()=>AnimeRampProfile.ValidateKey("Cloth",bad));
        }
        [Test] public void RejectInvalidProfile()
        {
            var p=Profile(0.2f); p.defaultRamp.thresholds=new[]{0.5f};
            Assert.Throws<ArgumentException>(()=>p.Validate());
            p=Profile(0.2f); p.track="PBR_PHYSICAL";
            Assert.Throws<ArgumentException>(()=>p.Validate());
        }
        [Test] public void SharedMaterialHasIndependentPerRendererProperties()
        {
            var shader=Shader.Find("Fate/Anime/ProgrammableCel");
            Assert.IsNotNull(shader,"Shader must import in a URP project");
            var mat=new Material(shader);
            var a=GameObject.CreatePrimitive(PrimitiveType.Sphere);
            var b=GameObject.CreatePrimitive(PrimitiveType.Sphere);
            try
            {
                var ar=a.GetComponent<Renderer>(); var br=b.GetComponent<Renderer>();
                ar.sharedMaterial=mat; br.sharedMaterial=mat;
                AnimeRampBinder.Apply(ar,0,Profile(0.25f),"Generic","",Vector3.forward);
                AnimeRampBinder.Apply(br,0,Profile(0.75f),"Generic","",Vector3.right);
                var ap=new MaterialPropertyBlock(); var bp=new MaterialPropertyBlock();
                ar.GetPropertyBlock(ap,0); br.GetPropertyBlock(bp,0);
                Assert.AreEqual(1f,ap.GetFloat("_FateRampCount"));
                Assert.AreEqual(0.25f,ap.GetVectorArray("_FateRampColors")[0].x);
                Assert.AreEqual(0.75f,bp.GetVectorArray("_FateRampColors")[0].x);
                Assert.AreEqual(0f,mat.GetFloat("_FateRampCount"));
                Assert.Throws<ArgumentException>(()=>AnimeRampBinder.Apply(ar,0,Profile(0.9f),"Generic","",Vector3.zero));
                ar.GetPropertyBlock(ap,0);
                Assert.AreEqual(0.25f,ap.GetVectorArray("_FateRampColors")[0].x);
            }
            finally { UnityEngine.Object.DestroyImmediate(a); UnityEngine.Object.DestroyImmediate(b); UnityEngine.Object.DestroyImmediate(mat); }
        }
    }
}
