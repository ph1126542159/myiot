#include "SlotTable.h"
#include <stdexcept>

namespace JNVDES100A::VDES
{
void SlotTable::applyVdeConfiguration(const VdeTerRuntimeConfiguration& configuration)
{
    _vdeDataSlots = configuration.dataSlots;
    _vdeConfigured = true;
}

namespace
{
void validate(std::uint8_t c, std::uint16_t s)
{
    if (c >= SlotTable::ChannelCount || s >= SlotTable::SlotsPerFrame)
        throw std::out_of_range("VDES slot index");
}
} // namespace

SlotState SlotTable::get(std::uint8_t c, std::uint16_t s) const
{
    validate(c, s);
    return _channels[c][s];
}

bool SlotTable::reserve(std::uint8_t c, std::uint16_t first, std::uint8_t count, SlotOwner owner,
                        std::uint8_t timeout)
{
    validate(c, first);
    if (count == 0 || count > 5 || timeout > 15)
        return false;
    for (std::uint8_t i = 0; i < count; ++i)
        if (_channels[c][(first + i) % SlotsPerFrame].owner != SlotOwner::Free)
            return false;
    for (std::uint8_t i = 0; i < count; ++i)
        _channels[c][(first + i) % SlotsPerFrame] = {owner, timeout};
    return true;
}

void SlotTable::release(std::uint8_t c, std::uint16_t first, std::uint8_t count)
{
    validate(c, first);
    for (std::uint8_t i = 0; i < count; ++i)
        _channels[c][(first + i) % SlotsPerFrame] = {};
}

void SlotTable::advanceFrame()
{
    for (auto& c : _channels)
        for (auto& s : c)
            if (s.owner != SlotOwner::Free && s.timeout > 0 && --s.timeout == 0)
                s = {};
}

std::vector<std::uint16_t> SlotTable::candidates(std::uint8_t c, std::uint16_t first,
                                                 std::uint16_t window, std::uint8_t count) const
{
    validate(c, first);
    std::vector<std::uint16_t> out;
    if (count == 0 || count > 5)
        return out;
    for (std::uint16_t n = 0; n < window && n < SlotsPerFrame; ++n)
    {
        auto s = std::uint16_t((first + n) % SlotsPerFrame);
        bool free = true;
        for (std::uint8_t i = 0; i < count; ++i)
            if (_channels[c][(s + i) % SlotsPerFrame].owner != SlotOwner::Free ||
                (_vdeConfigured && c >= 4 && !_vdeDataSlots[c].test((s + i) % SlotsPerFrame)))
            {
                free = false;
                break;
            }
        if (free)
            out.push_back(s);
    }
    return out;
}
} // namespace JNVDES100A::VDES
