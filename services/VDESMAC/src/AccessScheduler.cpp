#include "AccessScheduler.h"
#include <algorithm>
#include <vector>

namespace JNVDES100A::VDES
{
void AccessScheduler::applyVdeConfiguration(const VdeTerRuntimeConfiguration& configuration)
{
    _vdeDataSlots = configuration.dataSlots;
    _vdeRandomAccessSlots = configuration.randomAccessSlots;
    _vdeConfigured = true;
}

bool AccessScheduler::free(std::uint8_t c, std::uint16_t s, std::uint8_t n) const
{
    if (c >= _timeout.size() || n == 0 || n > 5)
        return false;
    for (std::uint8_t i = 0; i < n; ++i)
        if (_timeout[c][(s + i) % SlotsPerFrame])
            return false;
    return true;
}

void AccessScheduler::occupy(std::uint8_t c, std::uint16_t s, std::uint8_t n, std::uint8_t timeout)
{
    if (c >= _timeout.size())
        return;
    for (std::uint8_t i = 0; i < n && i < 5; ++i)
        _timeout[c][(s + i) % SlotsPerFrame] = timeout;
}

void AccessScheduler::observe(std::uint8_t c, std::uint16_t s, std::uint8_t n, std::uint8_t timeout)
{
    if (free(c, s, n))
        occupy(c, s, n, timeout);
}

void AccessScheduler::advanceFrame()
{
    for (auto& c : _timeout)
        for (auto& t : c)
            if (t)
                --t;
}

std::optional<std::uint16_t> AccessScheduler::select(const DdsFrame& r)
{
    if (r.channel >= _timeout.size() || r.slotCount == 0 || r.slotCount > 5)
        return std::nullopt;
    const auto start = std::uint16_t(r.slot % SlotsPerFrame);
    std::vector<std::uint16_t> choices;
    const std::uint16_t window = (r.accessScheme == "CSTDMA") ? 75 : 150;
    for (std::uint16_t i = 0; i < window; ++i)
    {
        auto s = std::uint16_t((start + i) % SlotsPerFrame);
        bool allowed = true;
        if (_vdeConfigured && r.family == "VDE")
            for (std::uint8_t n = 0; n < r.slotCount; ++n)
            {
                const auto slot = (s + n) % SlotsPerFrame;
                const bool random = r.accessScheme == "RATDMA" || r.accessScheme == "CSTDMA";
                if (!(random ? _vdeRandomAccessSlots[r.channel].test(slot)
                             : _vdeDataSlots[r.channel].test(slot)))
                    allowed = false;
            }
        if (allowed && free(r.channel, s, r.slotCount))
            choices.push_back(s);
    }
    if (choices.empty())
        return std::nullopt;
    std::uint16_t selected = choices.front();
    std::uint8_t timeout = 1;
    if (r.accessScheme == "RATDMA")
        selected = choices[static_cast<std::size_t>((r.sequence * 2654435761ULL) % choices.size())];
    else if (r.accessScheme == "SOTDMA")
    {
        selected = *std::min_element(choices.begin(), choices.end(),
                                     [&](auto a, auto b)
                                     {
                                         auto da = (a + SlotsPerFrame - start) % SlotsPerFrame;
                                         auto db = (b + SlotsPerFrame - start) % SlotsPerFrame;
                                         return da < db;
                                     });
        timeout = r.keepSlot ? 3 : 1;
    }
    else if (r.accessScheme == "ITDMA")
    {
        timeout = r.keepSlot ? 2 : 1;
        const auto increment = r.slotIncrement ? r.slotIncrement : 1;
        for (std::uint8_t i = 1; i < r.reservationCount; ++i)
        {
            auto future = std::uint16_t((selected + std::uint32_t(i) * increment) % SlotsPerFrame);
            if (free(r.channel, future, r.slotCount))
                occupy(r.channel, future, r.slotCount, timeout);
        }
    }
    else if (r.accessScheme == "FATDMA")
        timeout = 15;
    else if (r.accessScheme == "CSTDMA" && r.slotCount != 1)
        return std::nullopt;
    occupy(r.channel, selected, r.slotCount, timeout);
    return selected;
}
} // namespace JNVDES100A::VDES
