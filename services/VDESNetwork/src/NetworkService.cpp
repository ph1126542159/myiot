#include "NetworkService.h"

namespace JNVDES100A::VDES
{
LayerDescriptor NetworkService::descriptor() const
{
    return {"network", "VDES Network Layer", "network-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> NetworkService::processUp(const DdsFrame& frame)
{
    return {frame};
}

void NetworkService::applyVdeConfiguration(const VdeTerRuntimeConfiguration& configuration)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _scheduler.applyVdeConfiguration(configuration);
}

std::vector<DdsFrame> NetworkService::processDown(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    auto out = _scheduler.schedule(frame);
    return out ? std::vector<DdsFrame>{std::move(*out)} : std::vector<DdsFrame>{};
}

bool NetworkService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
