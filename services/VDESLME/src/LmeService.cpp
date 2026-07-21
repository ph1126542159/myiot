#include "LmeService.h"

namespace JNVDES100A::VDES
{
LayerDescriptor LmeService::descriptor() const
{
    return {"lme", "VDES Link Management Entity (LME)", "lme-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> LmeService::processUp(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (frame.slotCount > 0 && frame.slotCount <= 5)
        _slots.reserve(frame.channel, frame.slot, frame.slotCount, SlotOwner::Received, 1);
    return {frame};
}

void LmeService::applyVdeConfiguration(const VdeTerRuntimeConfiguration& configuration)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _slots.applyVdeConfiguration(configuration);
}

std::vector<DdsFrame> LmeService::processDown(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    DdsFrame out(frame);
    auto choices =
        _slots.candidates(frame.channel, frame.slot, SlotTable::SlotsPerFrame, frame.slotCount);
    if (choices.empty())
        return {};
    out.slot = choices.front();
    if (!_slots.reserve(out.channel, out.slot, out.slotCount, SlotOwner::OwnReservation, 1))
        return {};
    return {std::move(out)};
}

bool LmeService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
