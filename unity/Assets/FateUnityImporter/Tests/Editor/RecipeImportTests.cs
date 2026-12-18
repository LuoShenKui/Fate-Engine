using System.IO;
using FateUnityImporter.Editor;
using FateUnityImporter.Runtime;
using NUnit.Framework;
using UnityEngine;
using UnityEngine.TestTools;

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
                Assert.IsEmpty(asset.FidelityProfileId);
                Assert.IsNotEmpty(asset.Nodes);
                Assert.IsNotEmpty(asset.AssetBindings);
            }
            finally { Object.DestroyImmediate(asset); }
        }
        [TestCase("1", "fate.anime.classic", "fate.anime.classic")]
        [TestCase("2", "fate.anime.classic", "")]
        [TestCase("1", "../outside", "")]
        [TestCase("1", "https://example.net/profile", "")]
        [TestCase("1", "fate..classic", "")]
        public void FidelitySelectionIsOptionalVersionedAndSymbolic(string version, string id, string expected)
        {
            string path = Path.GetTempFileName();
            FateRecipeAsset recipe = null;
            try
            {
                File.WriteAllText(path,
                    "{\"recipe\":{\"id\":\"room.test\",\"params\":{\"fidelity_profile\":{\"schema_version\":" +
                    version + ",\"profile_id\":\"" + id + "\"}}}}");
                if (expected.Length == 0)
                    LogAssert.Expect(LogType.Warning, "Fate recipe has invalid fidelity_profile settings. Keeping the room's default rendering.");
                recipe = FateRecipeImporter.ImportFromJsonFile(path);
                Assert.AreEqual("room.test", recipe.RecipeId);
                Assert.AreEqual(expected, recipe.FidelityProfileId);
            }
            finally
            {
                if (recipe != null) Object.DestroyImmediate(recipe);
                File.Delete(path);
            }
        }
    }
}
