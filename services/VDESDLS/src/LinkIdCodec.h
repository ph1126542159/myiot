#pragma once
#include <cstdint>
#include <optional>

namespace JNVDES100A::VDES
{
struct LinkIdDecodeResult
{
    std::uint8_t linkId = 0;
    std::uint8_t correctedBits = 0;
};

class LinkIdCodec
{
  public:
    static std::uint32_t encode(std::uint8_t linkId);
    static std::optional<LinkIdDecodeResult> decode(std::uint32_t received,
                                                    std::uint8_t maxCorrectableBits = 7);
};
} // namespace JNVDES100A::VDES
