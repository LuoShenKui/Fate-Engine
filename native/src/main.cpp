#include "app_paths.h"
#include "native_bundle.h"
#include "native_bundle_receipt.h"
#include "native_session.h"
#ifdef FATE_NATIVE_REVIEWED_PLAYER
#include "native_reviewed_player.h"
#include "native_reviewed_package.h"
#endif
#ifndef FATE_NATIVE_PLAYER
#include "look_capture.h"
#endif
#include "native_window.h"
#include "scene_geometry.h"
#include "physics_world.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string_view>
#include <utility>

#ifdef FATE_NATIVE_EDITOR
#include "editor_play.h"
#ifdef FATE_NATIVE_LOCAL_DRAFT_PREVIEW_HOST
#include "native_local_draft_preview_host.h"
#endif
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
int RunComposedEditorOperatorFixture(const char*,const char*,bool,bool,bool,bool,bool);
int RunSceneMotionOperatorFixture(const char*,const char*,bool);
#endif
#ifdef FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST
int RunLocalDraftParentOperatorFixture(const char*,const char*);
#endif
#include "native_presented_body_skin_audit.h"
#include "native_reviewed_sole_trace.h"
int RunNativeEditor(const char* path);
#endif

namespace
{
using Receipt = NativeBundleReceipt;
int Run(int argc, char** argv, Receipt* receipt)
{
    std::string_view mode = argc > 1 ? argv[1] : "";
#ifdef FATE_NATIVE_PLAYER
#ifdef FATE_NATIVE_REVIEWED_PLAYER
    if(mode=="--check-reviewed-package"||mode=="--smoke-reviewed-package-exact-classic-causal") {
        if(!receipt&&argc==4)return CheckReviewedPackage(argv[2],argv[3],mode=="--smoke-reviewed-package-exact-classic-causal");
        std::cerr<<"Reviewed package requires external MANIFEST_SHA PROJECT_SHA.\n";return EXIT_FAILURE;
    }
    if(mode=="--reviewed-play-bounded"||mode=="--smoke-reviewed-play-bounded"){
        if(!receipt&&argc==5&&std::string_view(argv[4])=="doorless")
            return RunReviewedBoundedNativePlayerWindow(argv[2],argv[3],mode=="--smoke-reviewed-play-bounded");
        std::cerr<<"Bounded reviewed window requires PROJECT REVIEWED_SHA doorless.\n";return EXIT_FAILURE;
    }
    if(mode=="--smoke-reviewed-play-bounded-headless-tagged-2x"){
        if(!receipt&&argc==5&&std::string_view(argv[4])=="doorless")
            return RunReviewedBoundedNativePlayerTagged2xHeadless(argv[2],argv[3]);
        std::cerr<<"Bounded tagged 2x acceptance requires PROJECT REVIEWED_SHA doorless.\n";return EXIT_FAILURE;
    }
    if(mode=="--smoke-reviewed-play-bounded-headless"){
        if(!receipt&&argc==5&&std::string_view(argv[4])=="doorless")
            return RunReviewedBoundedNativePlayerHeadless(argv[2],argv[3]);
        std::cerr<<"Bounded reviewed acceptance requires PROJECT REVIEWED_SHA doorless.\n";return EXIT_FAILURE;
    }
    if(mode=="--reviewed-play"||mode=="--smoke-reviewed-play"||mode=="--smoke-reviewed-play-headless"||mode=="--smoke-reviewed-play-headless-2x"||mode=="--smoke-reviewed-play-headless-2x-static-world-shadow"||mode=="--smoke-reviewed-play-headless-2x-world-actor-shadows"||mode=="--smoke-reviewed-play-headless-exact-classic"||mode=="--smoke-reviewed-play-headless-exact-classic-mask-diagnostic"||mode=="--smoke-reviewed-play-headless-exact-classic-causal")
    {
        const bool mask_diagnostic=mode=="--smoke-reviewed-play-headless-exact-classic-mask-diagnostic";
        const bool causal_correctness=mode=="--smoke-reviewed-play-headless-exact-classic-causal";
        const bool exact_classic=mode=="--smoke-reviewed-play-headless-exact-classic"||mask_diagnostic||causal_correctness;
        const bool actor_cast=mode=="--smoke-reviewed-play-headless-2x-world-actor-shadows"||exact_classic;
        const bool static_world=mode=="--smoke-reviewed-play-headless-2x-static-world-shadow"||actor_cast;
        const bool doubled=mode=="--smoke-reviewed-play-headless-2x"||static_world;
        const bool nearest_door=mode=="--reviewed-play"&&argc==5&&std::string_view(argv[4])=="interactive-basic-door-nearest";
        if(!receipt&&(nearest_door||(!doubled&&argc==5&&std::string_view(argv[4])=="doorless")||
                      (argc==6&&std::string_view(argv[4])=="interactive-basic-door")))
            return RunReviewedNativePlayer(argv[2],argv[3],argc==6||nearest_door,argc==6?argv[5]:"",
                mode!="--reviewed-play",mode=="--smoke-reviewed-play-headless"||doubled,doubled,static_world,actor_cast,exact_classic,mask_diagnostic,causal_correctness,nearest_door);
        std::cerr<<"Reviewed Player requires PROJECT REVIEWED_SHA doorless | interactive-basic-door DOOR_ID | live interactive-basic-door-nearest.\n";
        return EXIT_FAILURE;
    }
#endif
    // The shipped entry supports signed Projects and portable bundles only.
    // No editor, asset look capture, arbitrary GLB or authoring CLI path.
    const bool bundle_mode=argc==2&&(mode=="--check-bundle"||mode=="--smoke-bundle"||mode=="--smoke-bundle-headless");
    const bool project_entry=argc==3&&(mode=="--view-project"||mode=="--check-project"||
        mode=="--check-world"||mode=="--smoke-project"||mode=="--smoke-project-headless");
    if(argc!=1&&!bundle_mode&&!project_entry)
    {
        std::cerr<<"Fate player accepts signed Project or portable bundle launch/check/smoke only.\n";
        return EXIT_FAILURE;
    }
#else
    if(mode=="--smoke-test-composed-editor-operator"){
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
        if(!receipt&&(argc==4||(argc==5&&(std::string_view(argv[4])=="--active-stop"||std::string_view(argv[4])=="--environment-revision"||std::string_view(argv[4])=="--static-prop-group"||std::string_view(argv[4])=="--static-prop-layout"||std::string_view(argv[4])=="--paired-mood-fidelity"))))
            return RunComposedEditorOperatorFixture(argv[2],argv[3],argc==5&&std::string_view(argv[4])=="--active-stop",argc==5&&std::string_view(argv[4])=="--environment-revision",argc==5&&std::string_view(argv[4])=="--static-prop-group",argc==5&&std::string_view(argv[4])=="--static-prop-layout",argc==5&&std::string_view(argv[4])=="--paired-mood-fidelity");
#endif
        std::cerr<<"Composed Editor operator requires the disabled-by-default disposable test fixture.\n";
        return EXIT_FAILURE;
    }
    if(mode=="--smoke-test-scene-motion-operator"||mode=="--smoke-test-scene-motion-import-operator"){
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
        if(!receipt&&argc==4)return RunSceneMotionOperatorFixture(argv[2],argv[3],mode=="--smoke-test-scene-motion-import-operator");
#endif
        std::cerr<<"Scene motion operator requires the disabled-by-default disposable test fixture.\n";
        return EXIT_FAILURE;
    }
    if(mode=="--smoke-test-local-draft-parent-operator"){
#ifdef FATE_NATIVE_LOCAL_DRAFT_PARENT_UI_TEST
        if(!receipt&&argc==4)return RunLocalDraftParentOperatorFixture(argv[2],argv[3]);
#endif
        std::cerr<<"Same-editor local draft operator mode is a disabled-by-default disposable test fixture only.\n";
        return EXIT_FAILURE;
    }
    if(mode=="--capture-static-character-inspection"){
#ifdef FATE_NATIVE_EDITOR
        if(!receipt&&argc>=13&&argc<=17)return CaptureNativeStaticCharacterInspection(argc,argv);
#endif
        std::cerr<<"Static character inspection requires enabled Editor, embedded GLB SHA SKIN LEFT RIGHT PX PY PZ RADIUS +z|-z NEW_DIRECTORY [--supersample-2x] [--face-ownership-off|--face-ownership-on|--face-light-profile PROFILE_JSON SHA].\n";
        return EXIT_FAILURE;
    }
    if(mode=="--local-draft-preview-window"){
#if defined(FATE_NATIVE_LOCAL_DRAFT_PREVIEW_HOST) && defined(__linux__)
        if(!receipt&&argc==4)return RunLocalDraftPreviewWindow(argv[2],argv[3]);
        if(!receipt&&argc==5&&std::string_view(argv[4])=="--parent-observed-kernel")
            return RunLocalDraftPreviewWindow(argv[2],argv[3],true);
#endif
        std::cerr<<"Editor local draft window requires enabled Linux Vulkan companion, exact saved candidate and LOCAL_SHA.\n";
        return EXIT_FAILURE;
    }
    if(mode=="--smoke-local-draft-preview-headless"){
#ifdef FATE_NATIVE_LOCAL_DRAFT_PREVIEW_HOST
        if(!receipt&&argc==4)return RunLocalDraftPreviewHeadless(argv[2],argv[3]);
#ifdef __linux__
        // Explicit restricted smoke-test observer, not ordinary preview or Player.
        if(!receipt&&argc==5&&std::string_view(argv[4])=="--observe-kernel-lifecycle")
            return RunLocalDraftPreviewHeadless(argv[2],argv[3],true);
#endif
#endif
        std::cerr<<"Editor local draft offscreen preview requires its enabled host, canonical saved candidate and LOCAL_SHA.\n";
        return EXIT_FAILURE;
    }
    if ((mode == "--edit-project" && argc == 3) || (mode == "--editor" && argc == 2))
    {
#ifdef FATE_NATIVE_EDITOR
        return RunNativeEditor(argc == 3 ? argv[2] : nullptr);
#else
        std::cerr << "The native editor has no shader backend on this platform.\n";
        return EXIT_FAILURE;
#endif
    }
#ifdef FATE_NATIVE_EDITOR
    if (mode == "--smoke-editor-play" && argc == 3)
        return GetRequestedRenderer() == bgfx::RendererType::Vulkan ? VerifyEditorPlay(argv[2]) : EXIT_FAILURE;
#endif
#endif
    std::string bundled_project;
    std::unique_ptr<NativeBundle> bundle;
    const char* project_file = argc >= 3 ? argv[2] : nullptr;
    if (receipt) receipt->Begin(Receipt::FileIntegrity,"portable bundle integrity was not established");
    const bool bundle_headless=argc==2 && mode=="--smoke-bundle-headless";
    const bool explicit_bundle = argc == 2 && (mode == "--check-bundle" || mode == "--smoke-bundle" || bundle_headless);
    if (argc == 1 || explicit_bundle)
    {
        const auto root=PortableBundleRoot();
        if (!root.empty())
        {
            try
            {
                bundle=std::make_unique<NativeBundle>(std::filesystem::u8path(root),receipt ? &receipt->manifest_sha256 : nullptr);
                if (receipt)
                {
                    receipt->file_count=bundle->FileCount();
                    receipt->Pass(Receipt::FileIntegrity);
                }
                const auto u=bundle->ProjectPath().u8string();
                bundled_project.assign(u.begin(),u.end());
            }
            catch (const std::exception& failure)
            {
                if (receipt) receipt->diagnostic=failure.what();
                std::cerr << "Bundle integrity check failed: " << failure.what() << '\n';
                return EXIT_FAILURE;
            }
        }
#ifndef FATE_NATIVE_PLAYER
        else if (!receipt) bundled_project=BundledProjectPath(); // Legacy macOS Resources layout.
#endif
        if (receipt && !bundle)
        {
            receipt->diagnostic="no portable bundle.json was found beside this runtime";
            std::cerr << receipt->diagnostic << '\n';
            return EXIT_FAILURE;
        }
        if (!bundled_project.empty())
        {
            project_file=bundled_project.c_str();
            mode=mode=="--check-bundle" ? "--check-world" :
                bundle_headless ? "--smoke-project-headless" :
                mode=="--smoke-bundle" ? "--smoke-project" : "--view-project";
        }
        else if (explicit_bundle
#ifdef FATE_NATIVE_PLAYER
                 || argc==1
#endif
                )
        {
            std::cerr << "No packaged project was found beside this runtime.\n";
            return EXIT_FAILURE;
        }
    }

    const bool headless_smoke = (argc == 3 || bundle_headless) && mode == "--smoke-project-headless";
    if (!receipt && headless_smoke && GetRequestedRenderer() != bgfx::RendererType::Vulkan)
    {
        std::cerr << "Headless project smoke requires the Vulkan backend.\n";
        return EXIT_FAILURE;
    }
#ifndef FATE_NATIVE_PLAYER
    if (argc == 4 && (mode == "--capture-looks" || mode == "--capture-look-motion" || mode == "--capture-look-orbit" || mode == "--capture-face-layers" || mode == "--capture-head-360" || mode == "--capture-npr-stages"))
    {
        if (GetRequestedRenderer() != bgfx::RendererType::Vulkan)
        {
            std::cerr << "Look review currently requires the offscreen Vulkan build.\n";
            return EXIT_FAILURE;
        }
        std::string error;
        const auto review = LoadNativeProject(project_file,error);
        if (!review) { std::cerr << error << '\n'; return EXIT_FAILURE; }
        const auto capture=mode=="--capture-npr-stages" ? NativeLookCapture::NprStages :
            mode=="--capture-head-360" ? NativeLookCapture::Head360 :
            mode=="--capture-face-layers" ? NativeLookCapture::FaceLayers :
            mode=="--capture-look-orbit" ? NativeLookCapture::Orbit :
            mode=="--capture-look-motion" ? NativeLookCapture::Motion : NativeLookCapture::Still;
        return CaptureNativeLooks(*review,argv[3],capture,project_file);
    }
#endif
    const bool check_save =
#ifdef FATE_NATIVE_PLAYER
        false;
#else
        argc == 4 && mode == "--check-save";
#endif
    const bool project_mode = headless_smoke || check_save || (project_file != nullptr &&
        (mode == "--check-project" || mode == "--check-world" || mode == "--check-navigator" || mode == "--view-project" || mode == "--smoke-project"));
    const bool check_world = project_mode && mode == "--check-world";
#ifdef FATE_NATIVE_PLAYER
    const bool view=project_mode&&mode=="--view-project";
    const bool smoke_test=headless_smoke||(project_mode&&mode=="--smoke-project");
#else
    const bool view = (argc == 3 && mode == "--view-glb") || (project_mode && mode == "--view-project");
    const bool inspect = argc == 3 && mode == "--inspect-glb";
    const bool smoke_test = headless_smoke || ((argc == 2 || argc == 3) && mode == "--smoke-test") ||
        (project_mode && mode == "--smoke-project");
#endif
    std::optional<SceneGeometry> geometry;
    std::optional<NativeProject> project;
    NativeProjectSource* presented_skin_source=nullptr;
#ifdef FATE_NATIVE_EDITOR
    std::optional<NativeProjectSource> presented_skin_loaded_source;
    const bool reviewed_sole_requested=std::getenv(NativeReviewedSoleTrace::environment)!=nullptr;
    if(std::getenv(NativePresentedBodySkinAudit::environment)||reviewed_sole_requested)
    {
        if(!headless_smoke||bundle||!project_mode)
        {
            std::cerr<<(reviewed_sole_requested?"Reviewed sole QA":"Presented body QA")
                <<" requires editor executable --smoke-project-headless signed Project.\n";return EXIT_FAILURE;
        }
        presented_skin_source=&presented_skin_loaded_source.emplace();
    }
#endif
    if (project_mode)
    {
        std::string error;
        if (receipt) receipt->Begin(Receipt::ProjectClosure,"packaged project did not load");
        project = bundle ? LoadNativeProjectWithFileAccess(project_file,error,*bundle) :
            LoadNativeProject(project_file,error,presented_skin_source);
        if (!project)
        {
            if (receipt) receipt->diagnostic=error;
            std::cerr << project_file << ": " << error << '\n';
            return EXIT_FAILURE;
        }
        if (bundle)
        {
            try { bundle->CheckProjectClosure(); }
            catch (const std::exception& failure)
            {
                if (receipt) receipt->diagnostic=failure.what();
                std::cerr << "Bundle verification failed: " << failure.what() << '\n';
                return EXIT_FAILURE;
            }
            std::cout << "Fate bundle verified " << bundle->FileCount()
                << " file hashes and the exact project dependency closure.\n";
        }
        if (receipt)
        {
            receipt->recipe=project->recipe_id;
            receipt->asset=project->asset_id;
            receipt->Pass(Receipt::ProjectClosure);
        }
        std::cout << "Fate Recipe " << project->recipe_id << " loaded asset " << project->asset_id
                  << " and " << project->bricks.size() << " verified Brick instance(s).\n";
        if (mode == "--check-project")
            for(const auto& actor:project->additional_actors){
                std::cout<<"Additional actor "<<actor.id<<" motion "<<actor.binding.character_motion_sha256
                    <<" clip "<<bool(actor.binding.character_motion)<<'\n';
                if(actor.binding.character_scene_features)std::cout<<"Additional scene feature binding "<<actor.id<<' '<<actor.binding.character_scene_feature_sha256<<'\n';
            }
        if (mode == "--check-project" && project->character)
        {
            std::size_t count=0;
            for (const auto& primitive:project->character->primitives) count+=primitive.camera_morphs.size();
            if (count) std::cout << count << " verified camera morph primitive binding(s).\n";
        }
        for (const auto& brick : project->bricks)
        {
            std::cout << "Brick " << brick.id << '@' << brick.version;
            if (brick.locked)
            {
                std::cout << " locked=" << std::boolalpha << *brick.locked;
            }
            std::cout << '\n';
        }
        if (mode == "--check-navigator")
        {
            if (VerifyNavigatorDoorCollision(project->geometry)) return EXIT_SUCCESS;
            std::cerr << "Native navigation obstacle acceptance failed.\n";
            return EXIT_FAILURE;
        }
        if (mode == "--check-project")
        {
            return EXIT_SUCCESS;
        }
    }
#ifndef FATE_NATIVE_PLAYER
    else if (inspect || view || (smoke_test && argc == 3))
    {
        std::string error;
        geometry = LoadGlbGeometry(argv[2], error);
        if (!geometry)
        {
            std::cerr << argv[2] << ": " << error << '\n';
            return EXIT_FAILURE;
        }
        std::cout << "GLB loaded: " << geometry->positions.size() / 3 << " vertices, "
                  << geometry->triangles.size() / 3 << " triangles.\n";
        if (inspect)
        {
            return EXIT_SUCCESS;
        }
    }
#endif
    if (argc != 1 && !smoke_test && !view && !check_world && !check_save)
    {
#ifdef FATE_NATIVE_PLAYER
        std::cerr<<"Fate player requires a signed Project or portable bundle.\n";
#else
        std::cerr << "Usage: fate_native_room [--smoke-test [navigation-fixture.glb] | --inspect-glb FILE.glb | --view-glb FILE.glb]\n"
                     "       fate_native_room [--check-project | --check-world | --check-navigator | --view-project | --smoke-project] PROJECT.json\n"
                     "       fate_native_room --smoke-project-headless PROJECT.json  (Vulkan)\n"
                     "       fate_native_room --editor | --edit-project PROJECT.json\n"
                     "       fate_native_room --check-save PROJECT.json SNAPSHOT.json\n"
                     "       fate_native_room [--check-bundle | --smoke-bundle | --smoke-bundle-headless]\n"
                     "       fate_native_room [--check-bundle | --smoke-bundle-headless] --receipt NEW_FILE.json\n"
                     "       fate_native_room [--capture-looks | --capture-look-motion | --capture-look-orbit | --capture-face-layers | --capture-head-360 | --capture-npr-stages] PROJECT.json NEW_DIRECTORY (Vulkan)\n";
#endif
        return EXIT_FAILURE;
    }

    std::unique_ptr<WorldKernel> world_kernel;
    const ProjectBrick* door_brick = nullptr;
    if (project)
    {
        const auto first_door = std::ranges::find_if(project->bricks,
            [](const auto& brick) { return brick.locked.has_value(); });
        if (first_door != project->bricks.end()) door_brick = &*first_door;
        if (check_save)
        {
            const auto path=std::filesystem::u8path(argv[3]);
            const bool verified=door_brick ? VerifyWorldSave(*project,path,*door_brick->locked) :
                VerifyDoorlessWorldSave(*project,path);
            if (!verified)
            {
                std::cerr << "Rust World Kernel disk snapshot could not be restored across processes.\n";
                return EXIT_FAILURE;
            }
            std::cout << "Rust World Kernel restored a disk snapshot in a new process.\n";
            return EXIT_SUCCESS;
        }
        if (receipt) receipt->Begin(Receipt::WorldKernel,"Rust World Kernel could not start");
        world_kernel = std::make_unique<WorldKernel>();
        if (!world_kernel->Start(*project)) return EXIT_FAILURE;
        if (smoke_test || check_world)
        {
            const auto failure=door_brick ? "Rust World Kernel door or snapshot verification failed" :
                "Rust World Kernel doorless Recipe snapshot verification failed";
            if (receipt) receipt->Begin(Receipt::WorldKernel,failure);
            const bool verified=door_brick ? VerifyWorldKernel(*world_kernel,*door_brick->locked) :
                VerifyDoorlessWorldKernel(*world_kernel,*project);
            if (!verified)
            {
                std::cerr << failure << ".\n";
                return EXIT_FAILURE;
            }
            if (receipt) receipt->Pass(Receipt::WorldKernel);
            std::cout << (door_brick ?
                "Rust World Kernel verified denial, unlock, interaction, and snapshot replay.\n" :
                "Rust World Kernel verified the exact doorless Recipe snapshot and restore.\n");
        }
        if (check_world) return EXIT_SUCCESS;
    }

    if (project) geometry = std::move(project->geometry);
    if (receipt)
    {
        if (GetRequestedRenderer()!=bgfx::RendererType::Vulkan)
        {
            receipt->diagnostic="headless project smoke requires the Vulkan backend";
            std::cerr << receipt->diagnostic << '\n';
            return EXIT_FAILURE;
        }
        receipt->Begin(Receipt::GraphicsSmoke,"offscreen smoke did not pass its runtime assertions; see process output");
    }
    const auto result=RunNativeSession(project, geometry, door_brick, std::move(world_kernel),
        project_mode ? project_file : nullptr, smoke_test, headless_smoke, receipt ? &receipt->smoke : nullptr,
        NativeSessionPurpose::Standalone,presented_skin_source);
    if (receipt && result==EXIT_SUCCESS) receipt->Pass(Receipt::GraphicsSmoke);
    return result;
}
}

int main(int argc, char** argv)
{
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    const std::string_view mode=argc>1 ? argv[1] : "";
    if (argc!=4 || std::string_view(argv[2])!="--receipt" ||
        (mode!="--check-bundle" && mode!="--smoke-bundle-headless"))
        return Run(argc,argv,nullptr);
    try
    {
        Receipt receipt(std::filesystem::u8path(argv[3]),mode);
        auto result=EXIT_FAILURE;
        try { result=Run(2,argv,&receipt); }
        catch (const std::exception& failure)
        {
            receipt.diagnostic=failure.what();
            std::cerr << receipt.diagnostic << '\n';
        }
        return receipt.Finish(result);
    }
    catch (const std::exception& failure)
    {
        std::cerr << "Bundle receipt: " << failure.what() << '\n';
        return EXIT_FAILURE;
    }
}
