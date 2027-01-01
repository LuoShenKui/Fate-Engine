#pragma once
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <cstdint>
struct NativeProject;
class NativeBoundedActorDraftSession;
class NativeActorCpuScheduler;
class NativeVerifiedPhysicalCpuSession;
class NativeLocalDraftCpuPreview;

// Private immutable local-source authority; never an externally reviewed
// owner, technical scene token, signature, renderer or product admission.
class NativeLocalDraftPreviewSource final
{
public:
    using Ptr=std::shared_ptr<const NativeLocalDraftPreviewSource>;
    ~NativeLocalDraftPreviewSource();
    NativeLocalDraftPreviewSource(const NativeLocalDraftPreviewSource&)=delete;
    NativeLocalDraftPreviewSource& operator=(const NativeLocalDraftPreviewSource&)=delete;
    const std::string& CandidateSha256() const{return sha_;}
    std::size_t ActorCount() const{return actors_;}
    bool RequiresExternalReview() const noexcept{return true;}
private:
    friend class SceneRenderer;
    friend class NativeBoundedActorDraftSession;
    friend class NativeActorCpuScheduler;
    friend class NativeVerifiedPhysicalCpuSession;
    friend class NativeLocalDraftCpuPreview;
    using Seal=std::map<std::string,std::pair<std::string,std::uintmax_t>>;
    NativeLocalDraftPreviewSource(NativeProject&&,std::filesystem::path,std::string,Seal,std::size_t);
    static Ptr Decode(const std::filesystem::path&,std::string_view,const Seal&,std::string&);
    bool Current(std::string&) const;
    const std::unique_ptr<const NativeProject> project_;
    const std::filesystem::path file_;
    const std::string sha_;
    const Seal seal_;
    const std::size_t actors_;
};
