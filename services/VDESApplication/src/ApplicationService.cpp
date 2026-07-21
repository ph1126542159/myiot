#include "ApplicationService.h"
#include "MessageParser.h"

namespace JNVDES100A::VDES
{
LayerDescriptor ApplicationService::descriptor() const
{
    return {"application", "VDES Application Layer", "application-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> ApplicationService::processUp(const DdsFrame& frame)
{
    return {MessageParser::classify(frame)};
}

std::vector<DdsFrame> ApplicationService::processDown(const DdsFrame& frame)
{
    return {MessageParser::classify(frame)};
}

bool ApplicationService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
