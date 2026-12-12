# Character Detail Lab (Unity 2022.3 / URP)

Import the **Character Detail Lab** sample from Package Manager. In an empty URP scene (disable other cameras), create an empty GameObject and add `CharacterDetailLab`, then enter Play Mode. The component creates four diagnostic meshes, maps, a camera and controls. Nothing is written to your game assets. Use Linear color space; choose a wide Game view so the control panel does not obscure the cards. No external asset is required.

Top row: eye cards (left specialized, right plain ramp). Bottom row: curved hair strips (left specialized, right plain ramp). Move light yaw to change the ramp, move view yaw to change the hair highlight direction, change iris floor or hair center; toggle Eye/Hair detail to disable each branch. Compare screenshots at identical camera settings; the A/B positions differ and thus are a visual diagnostic, not a pixel-identical perspective comparison. The camera is orthographic. The mask is procedurally generated only for this test; not production art.

For real assets use separate material slots with semantic `Eye` or `Hair` and `Fate/Anime/ProgrammableCel`. In `AnimeRampBinding` select the appropriate specialization and assign the maps. Eye mask R iris (exclude pupil), G glint, B lower fill; hair map RG tangent-plane flow, B/A separate highlight masks. Turn off sRGB for data maps; preserve hair alpha, UV0 and correct mesh tangents. Importing only the sample does not validate a real model.

Run the package Edit Mode tests (add `com.fate.render.anime` to manifest `testables` with Unity Test Framework installed), and check Console for shader errors. Record Unity version, URP version, graphics API and captures. Unity execution has not been performed by the authoring environment.
