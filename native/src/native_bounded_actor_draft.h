#pragma once
#include "native_local_draft_preview_source.h"
#include <array>
#include <cstdint>
#include <utility>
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
// Reopen a local V2 candidate explicitly as an UNREVIEWED data transaction.
// The filename is a workflow fence, not a signature or proof of provenance.
struct NativeBoundedActorDraftEditPeer {
    std::string id,template_id;
    std::array<float,3> start{},goal{};
    std::string support_sole_material;
    bool operator==(const NativeBoundedActorDraftEditPeer&) const=default;
};
struct NativeBoundedActorDraftTemplate {
    std::string id,manifest,manifest_sha256,runtime_sha256,material_sha256;
    std::array<std::string,3> motion_sha256;
    std::vector<std::string> sole_choices;
    bool operator==(const NativeBoundedActorDraftTemplate&) const=default;
};
struct NativeBoundedActorDraftRevision {
    std::filesystem::path project;
    std::string candidate_sha256,source_draft_sha256;
    std::vector<std::string> actor_ids;
    std::size_t dependency_count{};
    bool RequiresExternalReview() const noexcept{return true;}
};
class NativeBoundedActorDraftSession final
{
public:
    NativeBoundedActorDraftSession(NativeBoundedActorDraftSession&&)=default;
    NativeBoundedActorDraftSession& operator=(NativeBoundedActorDraftSession&&)=default;
    static std::optional<NativeBoundedActorDraftSession> Open(const std::filesystem::path&,std::string& error);
    const std::filesystem::path& ProjectFile() const{return project_;}
    const std::string& CandidateSha256() const{return candidate_sha_;}
    const std::vector<NativeBoundedActorDraftEditPeer>& Rows() const{return rows_;}
    const std::vector<NativeBoundedActorDraftTemplate>& Templates() const{return templates_;}
    std::size_t DependencyCount() const{return dependency_count_;}
    // Explicit local-only authorization tied to the retained exact candidate.
    // No external review/signature or automatic Play.
    NativeLocalDraftPreviewSource::Ptr PrepareLocalPreview(std::string_view expected_local_fingerprint,std::string& error) const;
    std::optional<NativeBoundedActorDraftRevision> SaveAs(const std::filesystem::path& fresh_sibling,
        const std::vector<NativeBoundedActorDraftEditPeer>& rows,std::string& error) const;
private:
    NativeBoundedActorDraftSession()=default;
    std::filesystem::path project_;
    std::string candidate_sha_,descriptor_;
    std::vector<NativeBoundedActorDraftEditPeer> rows_;
    std::vector<NativeBoundedActorDraftTemplate> templates_;
    std::map<std::string,std::pair<std::string,std::uintmax_t>> seal_;
    std::size_t dependency_count_{};
};
namespace fate::bounded_actor_draft_detail {
struct OpenedDraft {
    std::string bytes,sha;
    std::map<std::string,std::string> dependencies;
    std::vector<NativeBoundedActorDraftEditPeer> rows;
    std::vector<NativeBoundedActorDraftTemplate> templates;
};
struct EditedDescriptor {
    std::string bytes;
    std::map<std::string,std::string> dependencies;
};
std::optional<OpenedDraft> InspectDraft(const char* path,std::string& error);
std::optional<EditedDescriptor> EditDescriptor(const char* source_path,std::string_view captured_bytes,
    const std::vector<NativeBoundedActorDraftEditPeer>& rows,std::string& error);

// Internal optional decoder helpers. No owner, reviewed receipt or runtime
// admission may escape from draft validation.
std::optional<std::string> Descriptor(std::string_view v1,std::string_view recipe,
    const std::map<std::string,std::string>& dependency_sha256,
    const std::vector<NativeBoundedActorDraftPeer>& peers,std::string& error);
bool Validate(const char* path,std::string_view candidate_sha256,std::string& error);
}
