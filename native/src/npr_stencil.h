#pragma once

#include <bgfx/bgfx.h>
#include <cstdint>
#include <optional>

namespace NprStencil
{
// Shared character outline coverage. Do not read or replace other pass bits.
inline constexpr std::uint8_t outline = 0x01;
inline constexpr std::uint8_t visible_bangs = 0x02; // Legacy single actor owner 1.
// Bit zero is the union of visible outline coverage. Remaining seven bits
// encode one visible bangs owner, not a set of independent actor flags.
inline constexpr std::uint8_t bangs_owner_mask = 0xfe;
inline constexpr unsigned max_bangs_owners = 127;
inline constexpr std::optional<std::uint8_t> BangsOwner(unsigned actor_slot)
{
    if (actor_slot==0 || actor_slot>max_bangs_owners) return std::nullopt;
    return static_cast<std::uint8_t>(actor_slot<<1);
}
static_assert(BangsOwner(1)==visible_bangs);
inline constexpr auto keep_on_failure = BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP;

// In the pinned bgfx revision, the front RMask encodes the comparison mask
// and the back RMask encodes the write mask. The other bits are kept equal:
// bgfx applies a single function/reference/operation to both triangle faces.
inline void MarkValue(std::uint8_t bits,std::uint8_t value)
{
    const auto state = BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(value & bits)
        | keep_on_failure | BGFX_STENCIL_OP_PASS_Z_REPLACE;
    bgfx::setStencil(state | BGFX_STENCIL_FUNC_RMASK(0xff),
        state | BGFX_STENCIL_FUNC_RMASK(bits));
}

inline void Mark(std::uint8_t bits) { MarkValue(bits,bits); }

inline void Compare(std::uint8_t bits, std::uint8_t value)
{
    const auto state = BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(value & bits)
        | keep_on_failure | BGFX_STENCIL_OP_PASS_Z_KEEP;
    bgfx::setStencil(state | BGFX_STENCIL_FUNC_RMASK(bits),state);
}
}
