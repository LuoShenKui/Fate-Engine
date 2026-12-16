#include "animation_pose.h"
#include "audio_engine.h"
#include "navigation_mesh.h"
#include "native_project.h"
#include "physics_world.h"
#include "player_camera.h"
#include "scene_geometry.h"
#include "scene_renderer.h"
#include "world_kernel.h"

#define SDL_MAIN_HANDLED

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>
#include <flecs.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <filesystem>
#include <algorithm>
#include <string_view>

#include "native_session.h"
#include "native_window.h"

int RunNativeSession(
    const std::optional<NativeProject>& project, const std::optional<SceneGeometry>& geometry,
    const ProjectBrick* door_brick, std::unique_ptr<WorldKernel> world_kernel,
    const char* project_path, bool smoke_test, bool headless_smoke, NativeSmokeEvidence* evidence)
{
    // SDL_MAIN_HANDLED 表示应用自行提供 main()；SDL3 不需要旧版 SDL_SetMainReady()。
#if defined(__APPLE__)
    if (!smoke_test) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "0");
#endif
    if (!SDL_Init(headless_smoke ? SDL_INIT_EVENTS : (SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)))
    {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }

    SDL_Window* window = nullptr;
    NativeWindowHandles native_handles;
    int width = 1280;
    int height = 720;
    if (!headless_smoke)
    {
        window = SDL_CreateWindow("Fate Native Room - GPU Bootstrap", width, height,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (window == nullptr)
        {
            std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
            SDL_Quit();
            return EXIT_FAILURE;
        }
        if (!GetNativeWindowHandles(window, native_handles))
        {
            SDL_DestroyWindow(window);
            SDL_Quit();
            return EXIT_FAILURE;
        }
        if (!SDL_GetWindowSizeInPixels(window, &width, &height) || width <= 0 || height <= 0)
        {
            std::cerr << "SDL_GetWindowSizeInPixels returned an invalid size.\n";
            SDL_DestroyWindow(window);
            SDL_Quit();
            return EXIT_FAILURE;
        }
    }

    const auto quit_sdl = [window]
    {
        if (window != nullptr) SDL_DestroyWindow(window);
        SDL_Quit();
    };

    // 配置 bgfx 的真实平台句柄、目标后端和交换链尺寸。
    bgfx::Init init;
    init.type = GetRequestedRenderer();
    init.platformData.type = native_handles.handle_type;
    init.swapChain.nwh = native_handles.native_window;
    init.swapChain.ndt = native_handles.native_display;
    init.swapChain.width = headless_smoke ? 0u : static_cast<std::uint32_t>(width);
    init.swapChain.height = headless_smoke ? 0u : static_cast<std::uint32_t>(height);
    constexpr auto presentation = NativeWindowPresentation::LinearScene;
    init.reset = headless_smoke ? BGFX_RESET_NONE : NativeWindowResetFlags(presentation);

    if (!headless_smoke) init.swapChain.formatDepthStencil = NativeWindowDepthFormat(init.type);
    if (!bgfx::init(init))
    {
        std::cerr << "bgfx initialization failed for the requested renderer.\n";
        quit_sdl();
        return EXIT_FAILURE;
    }

    if (bgfx::getRendererType() != init.type)
    {
        std::cerr << "bgfx did not initialize the requested renderer.\n";
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }

    if (!smoke_test && !SDL_RaiseWindow(window))
    {
        std::cerr << "Could not bring the Native Room window forward: " << SDL_GetError() << '\n';
    }
    if (evidence) evidence->backend=bgfx::getRendererName(bgfx::getRendererType());
    std::cout << "Fate Native Room GPU bootstrap started.\n";
    std::cout << "Actual renderer: " << bgfx::getRendererName(bgfx::getRendererType()) << '\n';
    if (headless_smoke)
    {
        std::cout << "Vulkan offscreen rendering; no desktop swap chain.\n";
    }
    else
    {
        std::cout << "Window size: " << width << " x " << height << " pixels\n";
    }

    if (!headless_smoke)
    {
        // 设置窗口渲染通道的颜色与深度清除值。
        bgfx::setViewClear(
            0,
            BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL,
            scene_clear_color,
            1.0F,
            0
        );
        bgfx::setViewRect(0, 0, 0, static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height));
    }

    std::unique_ptr<SceneRenderer> renderer;
    if (geometry)
    {
        renderer = std::make_unique<SceneRenderer>();
        if (!renderer->Initialize(*geometry, smoke_test) || (project && project->character &&
            !renderer->SetCharacter(*project->character, project->character_position,project->character_binds_player)))
        {
            std::cerr << "GLB GPU drawing could not initialize; check the renderer shader bundle and offscreen attachment support.\n";
            renderer.reset();
            bgfx::shutdown();
            quit_sdl();
            return EXIT_FAILURE;
        }
    }

    const auto* fidelity = project ? project->SelectedFidelity() : nullptr;
    const auto* ramp = fidelity ? &fidelity->ramp : project && project->anime_ramp ? &*project->anime_ramp : nullptr;
    std::size_t runtime_fidelity = project && project->active_fidelity ? *project->active_fidelity : 0;
    bool anime_active = false;
    if (renderer && ramp)
    {
        if (fidelity) renderer->ApplyFidelity(*fidelity);
        else renderer->SetAnimeProfile(ramp);
        anime_active = renderer->SetAnimeEnabled(!smoke_test);
        renderer->SetOutlineEnabled(!smoke_test && (!fidelity || fidelity->outlines));
        std::cout << "Fate Anime Ramp profile: " << ramp->id << '\n';
    }

    AudioEngine audio(smoke_test);
    if (!smoke_test)
    {
        if (audio.Ready())
        {
            std::cout << "miniaudio playback device started." << std::endl;
        }
        else
        {
            std::cerr << "miniaudio playback device could not start.\n";
        }
    }

    PhysicsWorld physics;
    if (smoke_test)
    {
        physics.AddCollisionProbe();
    }

    std::vector<const ProjectBrick*> doors;
    if (project)
        for (const auto& brick : project->bricks)
            if (brick.locked.has_value()) doors.push_back(&brick);

    const bool door_cues_ready = doors.empty() || audio.InitializeDoorCues();
    if (!door_cues_ready) std::cerr << "Door audio fallback is unavailable.\n";
    const auto apply_door_state = [&](const nlohmann::json& state, std::size_t index = 0)
    {
        if (index >= doors.size()) return false;
        const bool locked = state.at("locked").get<bool>();
        const bool open = !locked && state.at("open").get<bool>();
        const auto pose = PoseFromDoorHinge(doors[index]->position, open);
        if (window != nullptr)
        {
            SDL_SetWindowTitle(window, locked ? "Fate Native Room | Door locked" :
                open ? "Fate Native Room | Door open" : "Fate Native Room | Door closed");
        }
        return physics.SetDoorPose(pose,index) && renderer->SetDoorPose(pose,index);
    };

    const auto sync_door = [&]()
    {
        const auto reply = world_kernel->Request({{"op", "snapshot"}});
        if (!reply.value("ok", false)) return false;
        const auto& states = reply.at("snapshot").at("doors");
        if (!states.is_array() || states.size() != doors.size()) return false;
        renderer->ClearDoorUseFeedback();
        for (std::size_t i = 0; i < doors.size(); ++i)
            if (!apply_door_state(states[i],i)) return false;
        return true;
    };
    std::filesystem::path save_path;
    if (world_kernel && !smoke_test && project_path)
    {
        save_path = WorldSavePath(project_path);
    }
    bool door_ok = (!world_kernel || sync_door()) && (!smoke_test || door_cues_ready);
    const auto apply_use = [&](const nlohmann::json& reply, std::size_t index)
    {
        if (!reply.value("ok",false) || !apply_door_state(reply.at("state"),index)) return false;
        if (reply.at("event").at("event") == "OnUsed")
        {
            const auto open = reply.at("state").at("open").get<bool>();
            if (project && project->door_use_feedback &&
                !renderer->StartDoorUseFeedback(index,open,*project->door_use_feedback)) return false;
            const auto origin = PoseFromDoorHinge(doors[index]->position,false).center;
            if (door_cues_ready && !audio.PlayDoorCue(open,origin))
            {
                std::cerr << "Door audio playback could not start.\n";
                return !smoke_test;
            }
        }
        return true;
    };
    const bool has_player = project && project->player_spawn.has_value();
    if (has_player)
    {
        door_ok = door_ok && physics.AddPlayer(*geometry, *project->player_spawn) &&
            renderer->SetPlayerFeet(physics.PlayerFeet());
    }
    const bool scene_navigation = project && project->character_route_goal.has_value();
    NavigationMesh scene_navmesh;
    if (scene_navigation && (!geometry || !scene_navmesh.Bake(geometry->positions,geometry->triangles) ||
        !physics.AddNavigator(*geometry,scene_navmesh,project->character_position,*project->character_route_goal)))
    {
        std::cerr << "Authored scene character route is unreachable; actor was not moved.\n";
        renderer.reset();
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }
    const auto distance_to_door = [&](std::size_t index)
    {
        const auto feet = physics.PlayerFeet();
        const auto& hinge = doors[index]->position;
        return std::hypot(feet[0] - hinge[0] - door_half_size[0],feet[1] - hinge[1],feet[2] - hinge[2]);
    };
    const auto nearest_door = [&]()
    {
        std::size_t best = 0;
        if (has_player)
            for (std::size_t i = 1; i < doors.size(); ++i)
                if (distance_to_door(i) < distance_to_door(best)) best = i;
        return best;
    };
    const auto interact = [&](const char* actor, std::size_t door = 0)
    {
        nlohmann::json request{{"op", "interact"}, {"door", door}, {"actor", actor}};
        if (has_player) request["distance_m"] = distance_to_door(door);
        return world_kernel->Request(request);
    };
    if (smoke_test)
        for (std::size_t i = 0; i < doors.size(); ++i)
            door_ok = physics.DoorBlocksPassage(doors[i]->position,i) && door_ok;
    if (smoke_test && has_player && world_kernel)
    {
        if (*door_brick->locked)
        {
            door_ok = door_ok && world_kernel->Request({{"op", "toggle_lock"}, {"door", 0}}).value("ok", false);
        }
        const auto far = interact("native-smoke");
        door_ok = door_ok && far.value("ok", false) && far.at("event").at("event") == "OnDenied" &&
            far.at("event").at("payload").get<std::string>().ends_with("reason=out_of_trigger") &&
            apply_use(far,0) && audio.VerifyDoorOutput(false);
    }

    NativeCharacterMotion motion;
    float character_seconds = 0.0F;
    const auto* clip = project && project->character_motion ? project->character_motion.get() : nullptr;
    const auto* locomotion = project && project->character_locomotion ? project->character_locomotion.get() : nullptr;
    const bool player_actor = project && project->character_binds_player;
    const bool negative_z_actor = project && project->character && project->character->faces_negative_z;
    float actor_yaw = CharacterFacingYaw(negative_z_actor,0.0F,1.0F);
    const auto save_session = [&](const std::filesystem::path& path)
    {
        if (!has_player) return world_kernel->Save(path);
        const auto checkpoint = physics.CapturePlayerCheckpoint(actor_yaw);
        return world_kernel->Save(path,&checkpoint);
    };
    const auto restore_session = [&](const std::filesystem::path& path)
    {
        PlayerCheckpoint checkpoint;
        if (!world_kernel->Load(path,has_player ? &checkpoint : nullptr)) return false;
        if (!sync_door())
        {
            door_ok = false; // An unusable host/collider cannot safely continue even before respawning.
            return false;
        }
        if (has_player)
        {
            physics.ApplyPlayerCheckpoint(checkpoint);
            actor_yaw = checkpoint.facing;
        }
        return true;
    };
    std::array<unsigned,3> observed_states{};
    bool observed_blend = false;
    bool observed_player_jump = false;
    bool observed_player_landing = false;
    unsigned actor_frames = 0;
    std::optional<SceneViewportTarget> actor_smoke_view;
    if (headless_smoke && ((locomotion && player_actor) || scene_navigation)) actor_smoke_view.emplace();
    if ((clip && (!project->character || !motion.Initialize(*project->character,*clip))) ||
        (locomotion && (!project->character || !motion.InitializeLocomotion(*project->character,*locomotion))))
    {
        std::cerr << "Character motion could not initialize on this rig.\n";
        renderer.reset();
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }
    PlayerCamera camera;
    const int smoke_frame_count = scene_navigation ? 600 : 132;
    bool navigator_walk_animation = false;
    bool navigator_idle_animation = false;
    float navigation_travel_m = 0.F;
    float navigation_largest_step = 0.F;
    float route_min_z = std::numeric_limits<float>::infinity();
    float route_max_z = -route_min_z;
    auto previous_navigation_feet = scene_navigation ? physics.NavigatorFeet() : std::array<float,3>{};
    int smoke_frames = 0;
    bool physics_ok = true;
    bool jump_verified = !has_player;
    bool neutral_pixels_verified = false;
    bool first_anime_band_verified = false;
    bool second_anime_band_verified = false;
    bool completed_style_check = false;
    flecs::world world;
    world.system<>("Physics")
        .kind(flecs::OnUpdate)
        .run([&](flecs::iter& frame)
        {
            physics_ok = physics.Advance(smoke_test ? PhysicsWorld::fixed_step : frame.delta_time());
        });
    world.system<>("Present")
        .kind(flecs::PostFrame)
        .run([&](flecs::iter& frame)
        {
            if (renderer)
            {
                if (has_player)
                {
                    physics_ok = renderer->SetPlayerFeet(physics.PlayerFeet()) && physics_ok;
                    const auto eye = camera.Place(physics);
                    renderer->SetCamera(eye);
                    auto listener = physics.PlayerFeet();
                    listener[1] += 1.35F;
                    auto forward = std::array{eye.target[0]-eye.eye[0],0.F,eye.target[2]-eye.eye[2]};
                    if (!eye.follow || std::hypot(forward[0],forward[2]) < 1e-3F)
                        forward = {0.F,0.F,1.F};
                    audio.SetListener(listener,forward);
                }
                const float delta = smoke_test ? static_cast<float>(PhysicsWorld::fixed_step) :
                    std::clamp(static_cast<float>(frame.delta_time()),0.0F,0.1F);
                renderer->AdvanceDoorUseFeedback(delta);
                if (player_actor)
                {
                    const auto measured = physics.ReadPlayerMotion();
                    const auto speed = std::hypot(measured.world_x,measured.world_z);
                    if (speed > 0.08F) actor_yaw = CharacterFacingYaw(negative_z_actor,measured.world_x,measured.world_z);
                    auto position = physics.PlayerFeet();
                    for (std::size_t i = 0; i < 3; ++i) position[i] += project->character_position[i];
                    renderer->PlaceCharacter(position,actor_yaw);
                    if (locomotion)
                    {
                        physics_ok = motion.AdvanceLocomotion(delta,speed,measured.grounded) &&
                            renderer->SetCharacterPose(motion.WorldPose()) && physics_ok;
                        ++observed_states[static_cast<std::size_t>(motion.State())];
                        const auto foot_y = physics.PlayerFeet()[1];
                        if (motion.State() == CharacterMotionState::Airborne && foot_y > (*project->player_spawn)[1] + 0.30F)
                            observed_player_jump = true;
                        if (observed_player_jump && measured.grounded &&
                            foot_y < (*project->player_spawn)[1] + 0.12F) observed_player_landing = true;
                        const auto weights = motion.BlendWeights();
                        observed_blend = observed_blend ||
                            std::ranges::count_if(weights,[](float weight){ return weight > 0.01F; }) >= 2;
                    }
                }
                if (scene_navigation)
                {
                    const auto feet = physics.NavigatorFeet();
                    const auto measured = physics.ReadNavigatorMotion();
                    if (std::hypot(measured.world_x,measured.world_z) > 0.05F)
                        actor_yaw = CharacterFacingYaw(negative_z_actor,measured.world_x,measured.world_z);
                    renderer->PlaceCharacter(feet,actor_yaw);
                    if (locomotion)
                    {
                        const auto speed = std::hypot(measured.world_x,measured.world_z);
                        physics_ok = motion.AdvanceLocomotion(delta,speed,measured.grounded) &&
                            renderer->SetCharacterPose(motion.WorldPose()) && physics_ok;
                        navigator_walk_animation = navigator_walk_animation || motion.State() == CharacterMotionState::Moving;
                        navigator_idle_animation = physics.NavigatorArrived() && motion.State() == CharacterMotionState::Idle;
                    }
                    if (smoke_test)
                    {
                        const auto traveled = std::hypot(feet[0]-previous_navigation_feet[0],feet[2]-previous_navigation_feet[2]);
                        navigation_travel_m += traveled;
                        navigation_largest_step = std::max(navigation_largest_step,traveled);
                        route_min_z = std::min(route_min_z,feet[2]);
                        route_max_z = std::max(route_max_z,feet[2]);
                        previous_navigation_feet = feet;
                    }
                }
                if (clip)
                {
                    physics_ok = motion.SampleLoop(character_seconds) &&
                        renderer->SetCharacterPose(motion.WorldPose()) && physics_ok;
                    character_seconds = std::fmod(character_seconds + delta, clip->duration_seconds);
                }
                renderer->Submit(width, height, !headless_smoke);
                if (actor_smoke_view)
                {
                    const auto present = renderer->SubmitViewport(*actor_smoke_view,256,192);
                    if (bgfx::isValid(present)) ++actor_frames;
                    else physics_ok = false;
                }
                renderer->EndFrame(bgfx::frame());
            }
            else
            {
                bgfx::touch(0);
                bgfx::frame();
            }
            if (smoke_test)
            {
                ++smoke_frames;
            }
        });

    bool running = door_ok;
    while (running)
    {
        SDL_Event event;
        bool jump = false;
        while (!headless_smoke && SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT ||
                event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            {
                running = false;
            }
            if (has_player && !smoke_test) camera.HandleEvent(event);
            if (has_player && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_SPACE)
            {
                jump = true;
            }
            if (renderer && project && !project->fidelity_profiles.empty() && event.type == SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key == SDLK_F6)
            {
                runtime_fidelity = (runtime_fidelity + 1) % project->fidelity_profiles.size();
                fidelity = &project->fidelity_profiles[runtime_fidelity];
                ramp = &fidelity->ramp;
                renderer->ApplyFidelity(*fidelity);
                anime_active = true;
                std::cout << "Fidelity: " << fidelity->label << '\n';
            }
            if (renderer && ramp && event.type == SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key == SDLK_N)
            {
                anime_active = renderer->SetAnimeEnabled(!anime_active);
                std::cout << (anime_active ? "NPR_ARTISTIC / ANIME" : "Neutral geometry") << std::endl;
            }
            if (renderer && ramp && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_O)
            {
                renderer->SetOutlineEnabled(!renderer->OutlineEnabled());
            }
            if (world_kernel && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
            {
                if (event.key.key == SDLK_E || event.key.key == SDLK_L)
                {
                    const auto index = nearest_door();
                    const auto reply = event.key.key == SDLK_E ? interact("player",index) :
                        world_kernel->Request({{"op", "toggle_lock"}, {"door", index}});
                    std::cout << reply.dump() << std::endl;
                    door_ok = event.key.key == SDLK_E ? apply_use(reply,index) :
                        (reply.value("ok",false) && apply_door_state(reply.at("state"),index));
                }
                else if (event.key.key == SDLK_F5 && !save_path.empty())
                {
                    const bool saved = save_session(save_path);
                    SDL_SetWindowTitle(window, saved ? "Fate Native Room | Snapshot saved" : "Fate Native Room | Save failed");
                }
                else if (event.key.key == SDLK_F9 && !save_path.empty())
                {
                    const bool loaded = restore_session(save_path);
                    SDL_SetWindowTitle(window, loaded ? "Fate Native Room | Snapshot restored" :
                        "Fate Native Room | Load failed");
                }
            }
        }

        if (!running)
        {
            break;
        }

        if (window != nullptr) ResizeSwapChain(window,native_handles,width,height,presentation);

        if (has_player)
        {
            if (smoke_test && world_kernel)
            {
                const auto feet = physics.PlayerFeet();
                jump_verified = jump_verified || feet[1] > 0.3F;
                physics.SetPlayerInput(0, feet[2] < door_brick->position[2] + 0.24F ? 1.0F : 0.0F,
                    smoke_frames == 12);
            }
            else
            {
                camera.ApplyMovement(physics, jump);
            }
        }

        if (smoke_test && world_kernel && smoke_frames == (has_player ? 62 : 12))
        {
            door_ok = renderer->DoorPixelsVerified(false) && physics.DoorBlocksPassage(door_brick->position);
            if (!door_ok) std::cerr << "Closed door did not pass pixel or passage verification.\n";
            if (has_player)
            {
                const auto feet = physics.PlayerFeet();
                door_ok = door_ok && jump_verified && feet[2] > door_brick->position[2] - 0.6F &&
                    feet[2] < door_brick->position[2];
                if (!door_ok)
                {
                    std::cerr << "Closed-door character probe failed: feet y=" << feet[1] << ", z=" << feet[2]
                              << ", jump=" << jump_verified << '\n';
                }
            }
            else if (*door_brick->locked)
            {
                door_ok = world_kernel->Request({{"op", "toggle_lock"}, {"door", 0}}).value("ok", false) && door_ok;
            }
            const auto reply = interact("native-smoke");
            door_ok = door_ok && reply.value("ok", false) && reply.at("event").at("event") == "OnUsed" &&
                apply_use(reply,0) && !physics.DoorBlocksPassage(door_brick->position) &&
                audio.VerifyDoorOutput(true);
            if (!door_ok)
            {
                std::cerr << "Door opening probe failed: " << reply.dump() << '\n';
            }
            for (std::size_t i = 1; i < doors.size(); ++i)
                door_ok = physics.DoorBlocksPassage(doors[i]->position,i) && door_ok;
            if (doors.size() > 1 && door_ok)
                std::cout << "Opening door 0 left " << doors.size()-1 << " sibling collision bodies closed.\n";
            renderer->RestartProbe();
        }
        if (smoke_test && renderer && ramp && smoke_frames == 92)
        {
            neutral_pixels_verified = renderer->GapPixelsVerified() &&
                (!world_kernel || renderer->DoorPixelsVerified(true));
            renderer->SetAnimeEnabled(true);
            renderer->SetRampLightY(0.5F);
            renderer->RestartProbe();
        }
        if (smoke_test && renderer && ramp && smoke_frames == 102)
        {
            first_anime_band_verified = renderer->AnimePixelsVerified();
            renderer->SetRampLightY(-0.8F);
            renderer->RestartProbe();
        }
        if (smoke_test && renderer && ramp && smoke_frames == 111)
        {
            second_anime_band_verified = renderer->AnimePixelsVerified() && renderer->OutlinePixelsVerified(false);
            renderer->SetOutlineEnabled(true);
            renderer->RestartProbe();
        }
        if (smoke_test && has_player && smoke_frames == 120)
        {
            completed_style_check = ramp
                ? renderer->AnimePixelsVerified() && (!world_kernel || renderer->OutlinePixelsVerified(true))
                : renderer->GapPixelsVerified() && (!world_kernel || renderer->DoorPixelsVerified(true));
            renderer->StartPerspectiveProbe();
        }
        running = door_ok && world.progress() && physics_ok && (!smoke_test || smoke_frames < smoke_frame_count);
    }

    if (evidence) evidence->frames=static_cast<unsigned>(smoke_frames);
    const bool final_style_verified = !renderer || (has_player ? completed_style_check :
        (ramp ? renderer->AnimePixelsVerified() && (!world_kernel || renderer->OutlinePixelsVerified(true))
              : renderer->GapPixelsVerified()));
    const bool pixels_verified = final_style_verified &&
        (!ramp || (neutral_pixels_verified && first_anime_band_verified && second_anime_band_verified)) &&
        (!has_player || renderer->PerspectivePixelsVerified());
    if (smoke_test && world_kernel)
    {
        door_ok = door_ok && (ramp ? neutral_pixels_verified : has_player ? completed_style_check : renderer->DoorPixelsVerified(true));
        if (has_player)
        {
            const auto feet = physics.PlayerFeet();
            door_ok = door_ok && feet[2] > door_brick->position[2] + 0.2F && std::abs(feet[1]) < 0.12F;
            if (!door_ok)
            {
                std::cerr << "Open-door character probe failed: feet y=" << feet[1] << ", z=" << feet[2] << '\n';
            }
        }
    }
    if (smoke_test && door_ok && world_kernel)
    {
        const auto previous = world_kernel->Request({{"op","snapshot"}});
        const auto used = world_kernel->Request({{"op","interact"},{"door",0},
            {"actor","native-smoke-audio"},{"distance_m",0}});
        door_ok = previous.value("ok",false) && used.value("ok",false) &&
            used.at("event").at("event") == "OnUsed" && used.at("state").at("open") == false &&
            apply_use(used,0) && audio.VerifyDoorOutput(true) && physics.DoorBlocksPassage(door_brick->position);
        const bool restored = previous.value("ok",false) && world_kernel->Request(
            {{"op","restore"},{"snapshot",previous.at("snapshot")}}).value("ok",false);
        door_ok = door_ok && restored && sync_door() && audio.VerifyDoorOutput(false);
        if (door_ok) std::cout << "Door OnUsed open/close produced finite spatial PCM; denied or restored state did not play a cue.\n";
    }
    if (smoke_test && door_ok && doors.size() > 1)
    {
        const auto original = world_kernel->Request({{"op","snapshot"}});
        if (!original.value("ok",false)) door_ok = false;
        else
        {
            const auto& before = original.at("snapshot").at("doors");
            if (before.at(1).at("locked").get<bool>())
                door_ok = world_kernel->Request({{"op","toggle_lock"},{"door",1}}).value("ok",false);
            if (door_ok)
            {
                const auto used = world_kernel->Request({{"op","interact"},{"door",1},{"actor","native-smoke-peer"},{"distance_m",0}});
                const auto after = world_kernel->Request({{"op","snapshot"}});
                door_ok = used.value("ok",false) && after.value("ok",false) &&
                    used.at("state").at("open").get<bool>() && apply_use(used,1) && audio.VerifyDoorOutput(true) &&
                    !physics.DoorBlocksPassage(doors[1]->position,1) &&
                    after.at("snapshot").at("doors").at(0) == before.at(0);
            }
            const bool restored = world_kernel->Request({{"op","restore"},{"snapshot",original.at("snapshot")}}).value("ok",false);
            door_ok = door_ok && restored && sync_door() && physics.DoorBlocksPassage(doors[1]->position,1);
            if (door_ok) std::cout << "Door 1 interaction changed only its own kernel state and Jolt collider; restored independently.\n";
        }
    }
    if (smoke_test && door_ok && world_kernel && project && project->door_use_feedback)
    {
        const auto style=*project->door_use_feedback;
        const auto original=world_kernel->Request({{"op","snapshot"}});
        renderer->SetCamera({});
        SceneViewportTarget vfx_target;
        constexpr std::uint16_t side=192;
        using Pixel=std::array<std::uint8_t,4>;
        using Shot=std::vector<Pixel>;
        const auto take=[&] {
            const auto texture=renderer->SubmitViewport(vfx_target,side,side);
            const auto read=bgfx::createTexture2D(side,side,false,1,bgfx::TextureFormat::RGBA8,
                BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
            Shot shot;
            if (bgfx::isValid(texture) && bgfx::isValid(read))
            {
                bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=texture});
                bgfx::frame();
                shot.resize(std::size_t(side)*side);
                const auto ready=bgfx::read({.handle=read},shot.data());
                if (ready==UINT32_MAX) shot.clear();
                else while (bgfx::frame()<ready) {}
            }
            if (bgfx::isValid(read)) bgfx::destroy(read);
            return shot;
        };
        const auto trigger=[&](std::size_t index,float distance) {
            return world_kernel->Request({{"op","interact"},{"door",index},
                {"actor","native-smoke-visual-feedback"},{"distance_m",distance}});
        };
        const auto verify=[&] {
            if (!original.value("ok",false) || doors.empty() || !sync_door()) return false;
            const auto quiet=take();
            const auto denied=trigger(0,100.F);
            if (quiet.empty() || !denied.value("ok",false) || denied.at("event").at("event")!="OnDenied" ||
                !apply_use(denied,0) || renderer->ActiveDoorUseFeedbackCount()!=0 || take()!=quiet) return false;
            std::array<std::size_t,2> pixels{};
            std::vector<bool> first(quiet.size());
            const auto total=std::min(doors.size(),std::size_t{2});
            for (std::size_t i=0;i<total;++i)
            {
                if (original.at("snapshot").at("doors").at(i).at("locked").get<bool>())
                {
                    const auto unlocked=world_kernel->Request({{"op","toggle_lock"},{"door",i}});
                    if (!unlocked.value("ok",false) || !apply_door_state(unlocked.at("state"),i)) return false;
                }
                const auto response=trigger(i,0.F);
                if (!response.value("ok",false) || response.at("event").at("event")!="OnUsed" ||
                    !apply_use(response,i) || renderer->ActiveDoorUseFeedbackCount()!=1) return false;
                const auto full=take();
                renderer->AdvanceDoorUseFeedback(style.seconds*0.5F);
                const auto midpoint=take();
                renderer->AdvanceDoorUseFeedback(style.seconds);
                const auto expired=take();
                if (full.size()!=quiet.size() || midpoint.size()!=full.size() || expired.size()!=full.size() ||
                    renderer->ActiveDoorUseFeedbackCount()!=0 || take()!=expired) return false;
                std::size_t start_delta=0, half_delta=0;
                for (std::size_t px=0;px<full.size();++px)
                {
                    if (full[px]!=expired[px])
                    {
                        if (i==0) first[px]=true;
                        else if (first[px]) return false;
                        ++pixels[i];
                    }
                    for (unsigned channel=0;channel<3;++channel)
                    {
                        start_delta+=std::abs(int(full[px][channel])-int(expired[px][channel]));
                        half_delta+=std::abs(int(midpoint[px][channel])-int(expired[px][channel]));
                    }
                }
                if (pixels[i]<12 || !half_delta || half_delta>=start_delta) return false;
            }
            // Verify that a live accent is explicitly discarded on snapshot
            // restore, and that restoration cannot replay the OnUsed cue.
            const auto again=trigger(0,0.F);
            if (!apply_use(again,0) || renderer->ActiveDoorUseFeedbackCount()!=1 ||
                !world_kernel->Request({{"op","restore"},{"snapshot",original.at("snapshot")}}).value("ok",false) ||
                !sync_door() || renderer->ActiveDoorUseFeedbackCount()!=0 || take()!=quiet) return false;
            std::cout << "Original Rust OnUsed door feedback: isolated pixels " << pixels[0] << '/' << pixels[1]
                << "; real denial unchanged, fade expires, snapshot restore exact and silent visually.\n";
            return true;
        };
        door_ok=verify();
        bgfx::resetView(SceneRenderer::viewport_view+1);
    }
    // 先释放 GPU 资源和交换链，再销毁 SDL 原生窗口。
    renderer.reset();
    actor_smoke_view.reset();
    world_kernel.reset();
    bgfx::shutdown();
    quit_sdl();

    if (!door_ok)
    {
        std::cerr << "Door state, collision, or GPU pose synchronization failed.\n";
        return EXIT_FAILURE;
    }
    if (!physics_ok)
    {
        std::cerr << "Jolt could not complete a physics step.\n";
        return EXIT_FAILURE;
    }
    if (smoke_test && locomotion && player_actor)
    {
        std::cout << "Player locomotion idle/move/air frames: "
                  << observed_states[0] << '/' << observed_states[1] << '/' << observed_states[2]
                  << "; blended=" << observed_blend << ", actual jump/land=" << observed_player_jump
                  << '/' << observed_player_landing << ", native actor-view frames=" << actor_frames << '\n';
        if (!observed_states[0] || !observed_states[1] || !observed_states[2] || !observed_blend ||
            !observed_player_jump || !observed_player_landing ||
            (headless_smoke && actor_frames != static_cast<unsigned>(smoke_frames)))
            return EXIT_FAILURE;
    }
    if (smoke_test && scene_navigation)
    {
        const auto end = physics.NavigatorFeet();
        const auto expected = *project->character_route_goal;
        const auto remaining = std::hypot(end[0]-expected[0],end[2]-expected[2]);
        std::cout << "Scene navigator: arrived=" << physics.NavigatorArrived() << ", remaining=" << remaining
            << " m, travelled=" << navigation_travel_m << " m, largest step=" << navigation_largest_step
            << " m, z range=" << route_min_z << '/' << route_max_z << ", native actor-view frames=" << actor_frames << '\n';
        if (locomotion)
            std::cout << "Scene navigator animation walk and idle after arrival: " << navigator_walk_animation
                << '/' << navigator_idle_animation << '\n';
        if (!physics.NavigatorArrived() || remaining > 0.25F || navigation_largest_step > 0.05F ||
            (locomotion && (!navigator_walk_animation || !navigator_idle_animation)) ||
            (headless_smoke && actor_frames != static_cast<unsigned>(smoke_frames))) return EXIT_FAILURE;
    }
    if (smoke_test && smoke_frames != smoke_frame_count)
    {
        std::cerr << "GPU smoke test exited before submitting all frames.\n";
        return EXIT_FAILURE;
    }
    if (smoke_test)
    {
        if (!physics.ProbeReachedFloor())
        {
            std::cerr << "Jolt collision probe did not settle on the floor.\n";
            return EXIT_FAILURE;
        }
        if (!audio.VerifyOfflineMix())
        {
            std::cerr << "miniaudio stereo mix did not produce the expected PCM signal.\n";
            return EXIT_FAILURE;
        }
        const bool navigation_ok = geometry
            ? VerifyNavigationDetour(geometry->positions, geometry->triangles)
            : VerifyNavigationDetour();
        if (!navigation_ok)
        {
            std::cerr << "Recast/Detour navigation probe did not route around the gap.\n";
            return EXIT_FAILURE;
        }
        if (!VerifyAnimationPose())
        {
            std::cerr << "ozz-animation did not produce the expected blended joint pose.\n";
            return EXIT_FAILURE;
        }
        if (!pixels_verified)
        {
            std::cerr << "GPU readback did not match the expected geometry or Anime Ramp colors.\n";
            return EXIT_FAILURE;
        }
        if (geometry)
        {
            std::cout << "GPU readback verified the GLB floor and open gap pixels.\n";
            if (ramp)
            {
                std::cout << "GPU readback matched two Fate Anime Ramp bands and verified the outline toggle.\n";
            }
            if (project)
            {
                std::cout << "Closed and open door poses verified by GPU pixels and Jolt passage queries.\n";
                if (has_player)
                {
                    std::cout << "Player jumped, stopped at the closed door, then passed it after opening.\n"
                                 "Perspective GPU readback verified the tracked player.\n";
                }
            }
        }
        std::cout << "ozz-animation sampled, blended, and propagated the joint pose.\n";
        std::cout << "Recast/Detour found a route around the gap.\n";
        std::cout << "miniaudio produced a finite, nonzero stereo PCM mix.\n";
        std::cout << "Jolt collision probe settled on the floor.\n";
        std::cout << "GPU smoke test submitted " << smoke_frames << " frames.\n";
    }
    std::cout << "Fate Native Room GPU bootstrap exited cleanly.\n";
    return EXIT_SUCCESS;
}
