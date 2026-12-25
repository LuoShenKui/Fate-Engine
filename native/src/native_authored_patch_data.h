#pragma once
#include <array>
#include <cstdint>
namespace fate::npr {
// DCC-exportable topology correspondence, not a solver or render API.
using ClothDerivativePair=std::array<std::uint32_t,2>;
struct AuthoredClothPatch {
    bool quad{};
    std::array<std::uint32_t,4> corners{};
    std::array<ClothDerivativePair,4> tangent{},vertical{};
    bool operator==(const AuthoredClothPatch&)const=default;
};
struct AuthoredClothCoordinate {
    std::uint32_t source,patch;float u,v;
    bool operator==(const AuthoredClothCoordinate&)const=default;
};
}
