#include "TransportService.h"

namespace JNVDES100A::VDES
{
LayerDescriptor TransportService::descriptor() const
{
    return {"transport", "VDES Transport Layer", "transport-arq-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> TransportService::processUp(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    std::uint32_t messageId = 0;
    std::uint16_t segmentIndex = 0;
    bool acknowledged = false;
    if (ReliableArq::parseControl(frame, messageId, segmentIndex, acknowledged))
    {
        if (acknowledged)
        {
            _arq.acknowledge(messageId, segmentIndex);
            return {};
        }
        auto retry = _arq.reject(messageId, segmentIndex);
        if (!retry)
            return {};
        retry->direction = FrameDirection::Down;
        return {std::move(*retry)};
    }

    std::vector<DdsFrame> outputs;
    std::uint32_t incomingId = 0;
    std::uint16_t incomingIndex = 0;
    if (ReliableArq::parseSegment(frame, incomingId, incomingIndex))
        outputs.push_back(ReliableArq::makeControl(frame, true));
    auto out = _codec.accept(frame);
    if (out)
    {
        out->direction = FrameDirection::Up;
        outputs.push_back(std::move(*out));
    }
    return outputs;
}

std::vector<DdsFrame> TransportService::processDown(const DdsFrame& frame)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (frame.primitive == "transport.tick")
        return _arq.poll();
    std::uint32_t messageId = 0;
    std::uint16_t segmentIndex = 0;
    bool acknowledged = false;
    if (ReliableArq::parseControl(frame, messageId, segmentIndex, acknowledged))
        return {frame};
    auto segments = _codec.segment(frame);
    _arq.track(segments);
    return segments;
}

bool TransportService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
