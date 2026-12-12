using FateUnityImporter.Editor;
using NUnit.Framework;
using UnityEngine;

namespace FateUnityImporter.Tests
{
    public class RecipeImportTests
    {
        [Test]
        public void ImportsOriginalCharacterFoundationExport()
        {
            var asset = FateRecipeImporter.ImportFromJsonFile("Assets/FateDemo/Imports/CharacterFoundationDemo.unity-export.json");
            try
            {
                Assert.AreEqual("checkpoint_room", asset.WorldBible.SceneId);
                Assert.AreEqual("npc-guard", asset.Personas[0].PersonaId);
                Assert.AreEqual("dots-ecs", asset.RuntimeStack);
                Assert.IsNotEmpty(asset.Nodes);
                Assert.IsNotEmpty(asset.AssetBindings);
            }
            finally { Object.DestroyImmediate(asset); }
        }
    }
}
