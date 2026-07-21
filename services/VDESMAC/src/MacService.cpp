#include "MacService.h"

namespace JNVDES100A::VDES
{
LayerDescriptor MacService::descriptor() const
{
    return {"mac", "VDES Media Access Control (MAC)", "mac-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> MacService::processUp(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _scheduler.observe(frame.channel, frame.slot, frame.slotCount);
    return {frame};
}

void MacService::applyVdeConfiguration(const VdeTerRuntimeConfiguration& configuration)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _scheduler.applyVdeConfiguration(configuration);
}

std::vector<DdsFrame> MacService::processDown(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto slot = _scheduler.select(frame);
    if (!slot)
        return {};
    DdsFrame out(frame);
    out.slot = *slot;
    return {std::move(out)};
}

bool MacService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
