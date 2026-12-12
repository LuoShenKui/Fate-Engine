using System;
using System.Globalization;
using System.IO;
using System.Linq;
using Newtonsoft.Json.Linq;
using FateUnityImporter.Runtime;
using UnityEditor;
using UnityEngine;

namespace FateUnityImporter.Editor
{
    public static class FateRecipeImporter
    {
        private const string DemoImportPath = "Assets/FateDemo/Imports/CharacterFoundationDemo.unity-export.json";
        private const string DemoAssetPath = "Assets/FateDemo/Generated/Resources/CharacterFoundationDemoRecipe.asset";
        private const string DemoBindingsRoot = "Assets/FateDemo/Generated/Bindings";

        public static FateRecipeAsset ImportFromJsonFile(string jsonPath)
        {
            if (!File.Exists(jsonPath))
            {
                throw new FileNotFoundException($"Fate recipe JSON not found: {jsonPath}", jsonPath);
            }

            var json = File.ReadAllText(jsonPath);
            using var jsonReader = new Newtonsoft.Json.JsonTextReader(new StringReader(json)) { DateParseHandling = Newtonsoft.Json.DateParseHandling.None };
            var root = JObject.Load(jsonReader);

            var recipeElement = TryProperty(root, "recipe", out var parsedRecipe) ? parsedRecipe : default;
            var recipeId = ReadString(recipeElement, "id", "fate.whitebox.character.foundation");
            var runtimeStack = ReadString(root, "runtime_stack", "dots-ecs");
            var nodes = ReadNodes(recipeElement);
            var bindings = ReadBindings(root);
            var profile = ReadCharacterFoundationProfile(recipeElement);

            var asset = ScriptableObject.CreateInstance<FateRecipeAsset>();
            asset.SetFromImportedData(
                json,
                DateTime.UtcNow.ToString("O", CultureInfo.InvariantCulture),
                recipeId,
                recipeId,
                ReadString(root, "host", "unity"),
                runtimeStack,
                Array.Empty<string>(),
                ReadRuntimeFeatureFlags(recipeElement),
                profile,
                ReadWorldBible(root),
                ReadPersonas(root),
                nodes,
                bindings,
                ReadFidelityProfileId(recipeElement),
                TryProperty(recipeElement, "params", out var parameters)
                    ? ReadString(parameters, "actor_visual_id", string.Empty) : string.Empty);

            return asset;
        }

        [MenuItem("Fate/Import Recipe JSON...")]
        public static void ImportSelectedJson()
        {
            var path = EditorUtility.OpenFilePanel("Import Fate Recipe JSON", Application.dataPath, "json");
            if (string.IsNullOrWhiteSpace(path))
            {
                return;
            }

            var asset = ImportFromJsonFile(path);
            var targetPath = EditorUtility.SaveFilePanelInProject(
                "Save Fate Recipe Asset",
                $"{asset.RecipeId.Replace('.', '_')}",
                "asset",
                "Choose where to save the generated ScriptableObject asset.");

            if (string.IsNullOrWhiteSpace(targetPath))
            {
                UnityEngine.Object.DestroyImmediate(asset);
                return;
            }

            asset = SaveRecipeAsset(asset, targetPath);
            CreateOrUpdateGeneratedBindingAssets(asset, Path.GetDirectoryName(targetPath)?.Replace("\\", "/") ?? "Assets/FateDemo/Generated/Bindings");
            Selection.activeObject = AssetDatabase.LoadAssetAtPath<FateRecipeAsset>(targetPath);
        }

        [MenuItem("Fate/Import Character Foundation Demo Recipe")]
        public static void ImportCharacterFoundationDemoRecipe()
        {
            if (!File.Exists(DemoImportPath))
            {
                Debug.LogError($"Demo import JSON missing: {DemoImportPath}");
                return;
            }

            var asset = ImportFromJsonFile(DemoImportPath);
            asset = SaveRecipeAsset(asset, DemoAssetPath);
            CreateOrUpdateGeneratedBindingAssets(asset, DemoBindingsRoot);
            Selection.activeObject = AssetDatabase.LoadAssetAtPath<FateRecipeAsset>(DemoAssetPath);
        }

        private static FateRecipeAsset SaveRecipeAsset(FateRecipeAsset asset, string targetPath)
        {
            EnsureFolderHierarchy(Path.GetDirectoryName(targetPath)?.Replace("\\", "/") ?? "Assets");
            var existing = AssetDatabase.LoadAssetAtPath<FateRecipeAsset>(targetPath);
            if (existing != null)
            {
                EditorUtility.CopySerialized(asset, existing);
                UnityEngine.Object.DestroyImmediate(asset);
                asset = existing;
                EditorUtility.SetDirty(existing);
            }
            else
            {
                AssetDatabase.CreateAsset(asset, targetPath);
            }

            AssetDatabase.SaveAssets();
            AssetDatabase.Refresh();
            return asset;
        }

        private static void CreateOrUpdateGeneratedBindingAssets(FateRecipeAsset recipeAsset, string generatedRoot)
        {
            EnsureFolderHierarchy(generatedRoot);
            foreach (var binding in recipeAsset.AssetBindings)
            {
                var folder = $"{generatedRoot}/{Sanitize(binding.NodeId)}";
                EnsureFolderHierarchy(folder);
                var basePath = $"{folder}/{Sanitize(binding.SlotId)}";
                binding.GeneratedAssetPath = CreateOrUpdateBindingAsset(binding, basePath);
            }

            EditorUtility.SetDirty(recipeAsset);
            AssetDatabase.SaveAssets();
            AssetDatabase.Refresh();
        }

        private static string CreateOrUpdateBindingAsset(FateAssetBinding binding, string basePath)
        {
            switch (binding.ResourceType)
            {
                case "mesh":
                case "prefab":
                    return CreateOrUpdatePrefab(binding, $"{basePath}.prefab");
                case "material":
                    return CreateOrUpdateMaterial(binding, $"{basePath}.mat");
                default:
                    return CreateOrUpdatePlaceholder(binding, $"{basePath}.asset");
            }
        }

        private static string CreateOrUpdatePrefab(FateAssetBinding binding, string assetPath)
        {
            var primitiveType = binding.SlotId.Contains("ladder") || binding.NodeId.Contains("ladder") ? PrimitiveType.Cube :
                binding.NodeId.Contains("actor") ? PrimitiveType.Capsule :
                PrimitiveType.Cube;
            var temp = GameObject.CreatePrimitive(primitiveType);
            temp.name = binding.SourceResourceId;
            if (primitiveType == PrimitiveType.Cube && binding.NodeId.Contains("ladder"))
            {
                temp.transform.localScale = new Vector3(0.5f, 3.5f, 1.2f);
            }

            var prefab = PrefabUtility.SaveAsPrefabAsset(temp, assetPath);
            UnityEngine.Object.DestroyImmediate(temp);
            return AssetDatabase.GetAssetPath(prefab);
        }

        private static string CreateOrUpdateMaterial(FateAssetBinding binding, string assetPath)
        {
            var material = AssetDatabase.LoadAssetAtPath<Material>(assetPath);
            if (material == null)
            {
                material = new Material(Shader.Find("Standard"));
                AssetDatabase.CreateAsset(material, assetPath);
            }

            material.name = binding.SourceResourceId;
            EditorUtility.SetDirty(material);
            return assetPath;
        }

        private static string CreateOrUpdatePlaceholder(FateAssetBinding binding, string assetPath)
        {
            var asset = AssetDatabase.LoadAssetAtPath<FatePlaceholderResourceAsset>(assetPath);
            if (asset == null)
            {
                asset = ScriptableObject.CreateInstance<FatePlaceholderResourceAsset>();
                AssetDatabase.CreateAsset(asset, assetPath);
            }

            asset.BindingId = binding.BindingId;
            asset.ResourceType = binding.ResourceType;
            asset.SourcePackageId = binding.SourcePackageId;
            asset.SourceResourceId = binding.SourceResourceId;
            asset.Notes = binding.Notes;
            EditorUtility.SetDirty(asset);
            return assetPath;
        }

        private static string ReadFidelityProfileId(JToken recipe)
        {
            if (!TryProperty(recipe, "params", out var parameters) ||
                !TryProperty(parameters, "fidelity_profile", out var selection))
                return string.Empty;

            // Keep this a symbolic ID. Never interpret an authored value as a path or URL.
            var id = ReadString(selection, "profile_id", string.Empty);
            if (!TryProperty(selection, "schema_version", out var version) ||
                version.Type != JTokenType.Integer || version.ToString(Newtonsoft.Json.Formatting.None) != "1" ||
                id.Length == 0 || id.Length > 96 ||
                !id.All(c => (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_') ||
                id[0] < 'a' || id[0] > 'z' || id.Contains(".."))
            {
                Debug.LogWarning("Fate recipe has invalid fidelity_profile settings. Keeping the room's default rendering.");
                return string.Empty;
            }

            return id;
        }

        private static FateCharacterFoundationProfile ReadCharacterFoundationProfile(JToken recipeElement)
        {
            var fields = TryProperty(recipeElement, "params", out var paramsElement) &&
                         TryProperty(paramsElement, "brick_fields", out var brickFields)
                ? brickFields
                : default;

            return new FateCharacterFoundationProfile
            {
                HeightMeters = ReadFieldNumber(fields, "humanoid-actor", "heightMeters", 1.78f),
                CapsuleRadiusMeters = 0.28f,
                CapsuleHeightMeters = ReadFieldNumber(fields, "humanoid-actor", "heightMeters", 1.78f),
                WalkSpeedMetersPerSecond = ReadFieldNumber(fields, "locomotion-ability", "walkSpeedMps", 1.42f),
                RunSpeedMetersPerSecond = ReadFieldNumber(fields, "locomotion-ability", "runSpeedMps", 3.8f),
                JumpHeightMeters = ReadFieldNumber(fields, "locomotion-ability", "jumpHeightMeters", 0.45f),
                LadderClimbSpeedMetersPerSecond = 1.9f,
                PickupReachMeters = ReadFieldNumber(fields, "pickup-interaction", "reachDistanceMeters", 1.25f),
                ThrowImpulseNewtons = ReadFieldNumber(fields, "throw-interaction", "throwSpeedMps", 11.5f) / 0.055f,
                StepLengthMeters = 0.75f,
            };
        }

        private static FateRuntimeFeatureFlagsRecord ReadRuntimeFeatureFlags(JToken recipeElement)
        {
            var flags = new FateRuntimeFeatureFlagsRecord();
            if (recipeElement == null ||
                !TryProperty(recipeElement, "params", out var paramsElement))
            {
                return flags;
            }

            if (TryProperty(paramsElement, "runtime_feature_flags", out var featureFlagsElement) &&
                featureFlagsElement.Type == JTokenType.Object &&
                TryProperty(featureFlagsElement, "npc_ai_enabled", out var npcAiEnabledElement) &&
                npcAiEnabledElement.Type == JTokenType.Boolean)
            {
                flags.NpcAiEnabled = (bool)npcAiEnabledElement;
                flags.RuntimeAiMode = flags.NpcAiEnabled ? FateRuntimeAiMode.Enabled : FateRuntimeAiMode.Disabled;
            }

            return flags;
        }

        private static FateWorldBibleRecord ReadWorldBible(JToken root)
        {
            if (!TryProperty(root, "world_bible", out var worldBibleElement) || worldBibleElement.Type != JTokenType.Object)
            {
                return new FateWorldBibleRecord
                {
                    SceneId = "character-foundation-demo",
                    CentralConflict = "trust_vs_survival",
                    PhaseSummary = "intro",
                };
            }

            return new FateWorldBibleRecord
            {
                SceneId = ReadString(worldBibleElement, "scene_id", "character-foundation-demo"),
                CentralConflict = ReadString(worldBibleElement, "central_conflict", "trust_vs_survival"),
                PhaseSummary = ReadString(worldBibleElement, "phase_summary", "intro"),
                WorldRules = ReadStringArray(worldBibleElement, "world_rules"),
                PublicLore = ReadStringArray(worldBibleElement, "public_lore"),
            };
        }

        private static FateNpcPersonaProfileRecord[] ReadPersonas(JToken root)
        {
            if (!TryProperty(root, "personas", out var personasElement) || personasElement.Type != JTokenType.Array)
            {
                return Array.Empty<FateNpcPersonaProfileRecord>();
            }

            return personasElement.Children().Select((persona) => new FateNpcPersonaProfileRecord
            {
                PersonaId = ReadString(persona, "id", string.Empty),
                DisplayName = ReadString(persona, "display_name", string.Empty),
                Role = ReadString(persona, "role", string.Empty),
                Faction = ReadString(persona, "faction", string.Empty),
                BackgroundSummary = ReadString(persona, "background_summary", string.Empty),
                PersonalityTags = ReadStringArray(persona, "personality_tags"),
                PublicFacts = ReadStringArray(persona, "public_facts"),
                SecretFacts = ReadStringArray(persona, "secret_facts"),
                InitialGoals = ReadStringArray(persona, "initial_goals"),
            }).ToArray();
        }

        private static FateRecipeNodeRecord[] ReadNodes(JToken recipeElement)
        {
            if (!TryProperty(recipeElement, "nodes", out var nodesElement) || nodesElement.Type != JTokenType.Array)
            {
                return Array.Empty<FateRecipeNodeRecord>();
            }

            return nodesElement.Children().Select((node) => new FateRecipeNodeRecord
            {
                NodeId = ReadString(node, "id", string.Empty),
                NodeType = ReadString(node, "type", string.Empty),
                BrickId = ReadString(node, "brickId", ReadString(node, "type", string.Empty)),
            }).ToArray();
        }

        private static FateAssetBinding[] ReadBindings(JToken root)
        {
            if (!TryProperty(root, "asset_bindings", out var bindingsElement) || bindingsElement.Type != JTokenType.Array)
            {
                return Array.Empty<FateAssetBinding>();
            }

            return bindingsElement.Children().Select((binding) => new FateAssetBinding
            {
                BindingId = ReadString(binding, "binding_id", string.Empty),
                NodeId = ReadString(binding, "node_id", string.Empty),
                SlotId = ReadString(binding, "slot_id", string.Empty),
                AssetRef = ReadString(binding, "asset_ref", string.Empty),
                ResourceType = ReadString(binding, "resource_type", "prefab"),
                UnityTargetType = ReadString(binding, "unity_target_type", "Object"),
                SourcePackageId = ReadString(binding, "source_package_id", string.Empty),
                SourcePackageVersion = ReadString(binding, "source_package_version", string.Empty),
                SourceResourceId = ReadString(binding, "source_resource_id", string.Empty),
                BindingKind = ReadString(binding, "binding_kind", string.Empty),
                UnityTargetPath = ReadString(binding, "unity_target_path", string.Empty),
                Required = TryProperty(binding, "required", out var requiredElement) && requiredElement.Type == JTokenType.Boolean && (bool)requiredElement,
                Notes = ReadString(binding, "notes", string.Empty),
                Issues = TryProperty(binding, "issues", out var issuesElement) && issuesElement.Type == JTokenType.Array
                    ? issuesElement.Children().Where((item) => item.Type == JTokenType.String).Select((item) => (string)item ?? string.Empty).ToArray()
                    : Array.Empty<string>(),
            }).ToArray();
        }

        private static float ReadFieldNumber(JToken brickFields, string brickId, string key, float fallback)
        {
            if (brickFields?.Type != JTokenType.Object || !TryProperty(brickFields, brickId, out var fieldList) || fieldList.Type != JTokenType.Array)
            {
                return fallback;
            }

            foreach (var field in fieldList.Children())
            {
                if (ReadString(field, "key", string.Empty) != key)
                {
                    continue;
                }

                if (TryProperty(field, "value", out var valueElement) && (valueElement.Type == JTokenType.Float || valueElement.Type == JTokenType.Integer))
                {
                    return (float)valueElement;
                }
            }

            return fallback;
        }

        private static bool TryProperty(JToken token, string key, out JToken value)
        {
            value = (token as JObject)?[key];
            return value != null;
        }

        private static string ReadString(JToken element, string propertyName, string fallback)
        {
            if (element?.Type == JTokenType.Object && TryProperty(element, propertyName, out var property) && property.Type == JTokenType.String)
            {
                return (string)property ?? fallback;
            }
            return fallback;
        }

        private static string[] ReadStringArray(JToken element, string propertyName)
        {
            if (!TryProperty(element, propertyName, out var arrayElement) || arrayElement.Type != JTokenType.Array)
            {
                return Array.Empty<string>();
            }

            return arrayElement
                .Children()
                .Where((item) => item.Type == JTokenType.String)
                .Select((item) => (string)item ?? string.Empty)
                .ToArray();
        }

        private static void EnsureFolderHierarchy(string assetFolder)
        {
            var normalized = assetFolder.Replace("\\", "/");
            if (AssetDatabase.IsValidFolder(normalized))
            {
                return;
            }

            var parts = normalized.Split('/');
            var current = parts[0];
            for (var index = 1; index < parts.Length; index += 1)
            {
                var next = $"{current}/{parts[index]}";
                if (!AssetDatabase.IsValidFolder(next))
                {
                    AssetDatabase.CreateFolder(current, parts[index]);
                }
                current = next;
            }
        }

        private static string Sanitize(string value) =>
            string.IsNullOrWhiteSpace(value) ? "unnamed" : value.Replace(".", "_").Replace(":", "_").Replace("/", "_");
    }
}
