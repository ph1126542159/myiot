#include "NetworkScheduler.h"
#include <algorithm>

namespace JNVDES100A::VDES
{
void NetworkScheduler::applyVdeConfiguration(const VdeTerRuntimeConfiguration& configuration)
{
    _vdeDataSlots = configuration.dataSlots;
    _vdeConfigured = true;
}

bool NetworkScheduler::free(std::uint8_t c, std::uint16_t s, std::uint8_t n) const
{
    if (c >= _used.size() || n == 0 || n > 5)
        return false;
    for (std::uint8_t i = 0; i < n; ++i)
        if (_used[c].test((s + i) % SlotsPerFrame) ||
            (_vdeConfigured && c >= 4 && !_vdeDataSlots[c].test((s + i) % SlotsPerFrame)))
            return false;
    return true;
}

double NetworkScheduler::utilization(std::uint8_t c) const
{
    return c < _used.size() ? double(_used[c].count()) / SlotsPerFrame : 1.0;
}

void NetworkScheduler::release(std::uint8_t c, std::uint16_t s, std::uint8_t n)
{
    if (c >= _used.size())
        return;
    for (std::uint8_t i = 0; i < n && i < 5; ++i)
        _used[c].reset((s + i) % SlotsPerFrame);
}

std::optional<DdsFrame> NetworkScheduler::schedule(const DdsFrame& input)
{
    DdsFrame out(input);
    std::uint8_t base = 4;
    if (input.family == "AIS")
    {
        base = 0;
        out.priority = 0;
    }
    else if (input.family == "ASM")
    {
        base = 2;
        out.priority = 1;
    }
    else
    {
        out.family = "VDE";
        out.priority = 2;
    }
    out.channel = utilization(base) <= utilization(base + 1) ? base : std::uint8_t(base + 1);
    if (utilization(out.channel) > 0.90)
        return std::nullopt;
    for (std::uint16_t offset = 0; offset < 150; ++offset)
    {
        auto slot = std::uint16_t((input.slot + offset) % SlotsPerFrame);
        if (free(out.channel, slot, out.slotCount))
        {
            out.slot = slot;
            for (std::uint8_t i = 0; i < out.slotCount; ++i)
                _used[out.channel].set((slot + i) % SlotsPerFrame);
            return out;
        }
    }
    return std::nullopt;
}
} // namespace JNVDES100A::VDES
