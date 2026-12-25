#pragma once
#include "native_jolt_garment.h"
#include "native_scene_wind.h"
#include "native_garment_proxy.h"
#include "native_garment_reference.h"
#include "native_cloth_body_mesh.h"
#include "native_skinned_character.h"

// The Jolt cage runs locally at 120 Hz, independently of camera/display.
// Root acceleration is transformed to garment-local inertia; published mesh
// positions are sampled only at the authored presentation exposure.
class NativeCharacterCloth
{
public:
    using Vec=NativeJoltGarment::Vec;
    struct ActorFrame {Vec origin{};float yaw{};};
    bool Initialize(const SkinnedCharacter& asset,std::size_t garment_index,std::span<const CharacterMatrix> pose);
    // Editor-only dry initialization; leaves the global Jolt registration as found.
    static bool Preflight(const SkinnedCharacter& asset,std::size_t garment_index);
    // Authoring helper derives the explicit top-waist body bone list from the signed mesh.
    static std::optional<std::vector<std::string>> SuggestWaistGuideNodes(const SkinnedCharacter& asset,std::size_t garment_index);
    bool Advance(std::span<const CharacterMatrix> pose,const ActorFrame& frame,float dt,fate::npr::SceneWind world_wind={});
    const std::vector<Vec>& DisplayMesh()const{return mapped_;}
    const NativeJoltGarment::StepResult& LastStep()const{return last_;}
    std::uint64_t Steps()const{return steps_;}
    float MappedStrain()const{return mapped_strain_;}
    std::size_t GarmentIndex()const{return index_;}
    NativeJoltGarment::Topology Topology()const{return solver_.MeshTopology();}
private:
    using Axis=NativeJoltGarment::Axis;
    const SkinnedCharacter* asset_{};
    std::size_t index_{};
    std::uint32_t skin_{};
    NativeJoltGarment solver_;
    std::optional<fate::npr::GarmentProxy> proxy_;
    std::optional<fate::npr::ClothBodyMesh> body_mesh_;
    std::vector<std::uint32_t> body_indices_;
    // Optional signed top-cage guide. Samples are immutable authored waist
    // vertices whose skin weights belong only to declared body bones.
    struct WaistGuideParticle {
        std::size_t cage{};
        std::vector<std::pair<std::uint32_t,double>> weights;
        double total{};
    };
    std::vector<std::uint32_t> waist_guide_ids_;
    std::vector<WaistGuideParticle> waist_guide_;
    bool BuildWaistGuide();
    bool ApplyWaistGuide(std::span<const CharacterMatrix> pose,std::vector<Vec>& target)const;
    std::vector<Vec> previous_body_,sample_body_;
    std::vector<Vec> rest_,mapped_,previous_reference_,sample_reference_;
    // Pose bytes and immutable rest-edge lengths are copied only after successful evaluation.
    std::vector<CharacterMatrix> reference_pose_;
    std::vector<float> rest_edge_lengths_;
    std::array<Axis,2> previous_axes_{};
    std::optional<ActorFrame> previous_frame_;
    Vec velocity_{},inertia_{};
    double accumulator_{};
    std::uint64_t steps_{};
    NativeJoltGarment::StepResult last_{};
    float mapped_strain_{};
    bool Reference(std::span<const CharacterMatrix> pose,std::vector<Vec>& target,std::array<Axis,2>& axes,std::vector<Vec>& body)const;
};
