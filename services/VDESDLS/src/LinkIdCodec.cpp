#include "LinkIdCodec.h"
#include <array>
#include <limits>

namespace JNVDES100A::VDES
{
namespace
{
constexpr std::uint32_t ScramblingWord = 0xc2e28e4fU;
constexpr std::array<std::uint32_t, 6> GeneratorRows = {0x82e9e996U, 0x41d5d555U, 0x23b33333U,
                                                        0x130f8f0fU, 0x087f00ffU, 0x04007fffU};

std::uint8_t hammingDistance(std::uint32_t value)
{
    std::uint8_t count = 0;
    while (value != 0)
    {
        value &= value - 1;
        ++count;
    }
    return count;
}
} // namespace

std::uint32_t LinkIdCodec::encode(std::uint8_t linkId)
{
    std::uint32_t word = ScramblingWord;
    linkId &= 0x3fU;
    for (std::size_t bit = 0; bit < GeneratorRows.size(); ++bit)
        if ((linkId >> bit) & 1U)
            word ^= GeneratorRows[GeneratorRows.size() - 1 - bit];
    return word;
}

std::optional<LinkIdDecodeResult> LinkIdCodec::decode(std::uint32_t received,
                                                      std::uint8_t maxCorrectableBits)
{
    std::uint8_t bestDistance = std::numeric_limits<std::uint8_t>::max();
    std::uint8_t bestId = 0;
    bool tied = false;
    for (std::uint8_t id = 0; id < 64; ++id)
    {
        const auto distance = hammingDistance(received ^ encode(id));
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestId = id;
            tied = false;
        }
        else if (distance == bestDistance)
            tied = true;
    }
    if (tied || bestDistance > maxCorrectableBits)
        return std::nullopt;
    return LinkIdDecodeResult{bestId, bestDistance};
}
} // namespace JNVDES100A::VDES
