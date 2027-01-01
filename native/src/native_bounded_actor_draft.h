#pragma once
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The user specifies every additional owner and route. This first authoring
// transaction deliberately reuses the one already cooked primary asset;
// independent asset assignment is not implied.
struct NativeBoundedActorDraftPeer {
    std::string id;
    std::array<float,3> start{},goal{};
    std::string support_sole_material;
};
struct NativeBoundedActorDraft {
    std::filesystem::path project;
    std::string candidate_sha256,source_v1_sha256;
    std::vector<std::string> actor_ids;
    std::size_t dependency_count{};
    // Candidate digest identifies bytes, never external review or admission.
    bool RequiresExternalReview() const noexcept{return true;}
};
namespace fate::bounded_actor_draft_detail {
// Internal optional decoder helpers. No owner, reviewed receipt or runtime
// admission may escape from draft validation.
std::optional<std::string> Descriptor(std::string_view v1,std::string_view recipe,
    const std::map<std::string,std::string>& dependency_sha256,
    const std::vector<NativeBoundedActorDraftPeer>& peers,std::string& error);
bool Validate(const char* path,std::string_view candidate_sha256,std::string& error);
}
