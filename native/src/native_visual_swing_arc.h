#pragma once
#include "native_skinned_character.h"
#include <functional>

struct VisualSwingArcStyle
{
    float onset_degrees{},cap_degrees{};
    float backward_onset_degrees{},backward_cap_degrees{}; // 0/0 keeps legacy behavior
    bool operator==(const VisualSwingArcStyle&) const=default;
};

// Artist-controlled post-support swing-leg presentation. The support solver,
// actor root, input and animation clock remain untouched. Only the selected
// rigid thigh subtree is rotated; the caller may reject a pose for spring
// collision constraints. Held exposures retain the previous art correction.
class NativeVisualSwingArc
{
public:
    static bool ValidStyle(VisualSwingArcStyle style);
    bool Bind(std::span<const std::optional<std::uint32_t>> parents,
        std::uint32_t upper,std::uint32_t lower,bool faces_negative_z,VisualSwingArcStyle style);
    bool Apply(std::span<CharacterMatrix> pose,bool eligible,bool authored_publication,
        const std::function<bool(std::span<const CharacterMatrix>)>& accepts_pose={});
    void Reset(){applied_=0.F;raw_flex_=0.F;retreated_=false;}
    float AppliedDegrees() const{return applied_;}
    float RawFlexDegrees() const{return raw_flex_;}
    bool Retreated() const{return retreated_;}
    static bool Disjoint(const NativeVisualSwingArc&,const NativeVisualSwingArc&);
private:
    std::uint32_t hip_{},upper_{},lower_{},size_{};
    bool negative_z_{},retreated_{};
    VisualSwingArcStyle style_{};
    float applied_{},raw_flex_{};
    std::vector<std::uint32_t> descendants_;
};
