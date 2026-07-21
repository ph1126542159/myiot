#include "DlsService.h"
#include "DlsCodec.h"
#include "VdeTerMessageCodec.h"

namespace JNVDES100A::VDES
{
LayerDescriptor DlsService::descriptor() const
{
    return {"dls", "VDES Data Link Service (DLS)", "dls-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> DlsService::processUp(const DdsFrame& frame)
{
    DdsFrame out(frame);
    auto payload = frame.family == "AIS" ? DlsCodec::decodeAis(frame.payload)
                                         : DlsCodec::decodeVdes(frame.payload);
    if (!payload)
        return {};
    out.payload = std::move(*payload);
    if (frame.family == "VDE")
    {
        if (out.payload.size() >= 2 && out.payload[0] == 'V' && out.payload[1] == 'T')
            return {std::move(out)};
        auto messages = VdeTerMessageCodec::decodePacket(out.payload);
        if (!messages)
            return {};
        if (messages->size() == 1 &&
            ((*messages)[0].type == VdeTerMessageType::ResourceAllocation ||
             (*messages)[0].type == VdeTerMessageType::Acknowledgement))
        {
            std::lock_guard<std::mutex> lock(_mutex);
            const auto tdmaFrame = static_cast<std::uint32_t>(frame.slot / 15);
            if ((*messages)[0].type == VdeTerMessageType::ResourceAllocation)
                _resources.acceptAllocation((*messages)[0], tdmaFrame);
            else
                _resources.acceptAcknowledgement((*messages)[0], tdmaFrame);
            std::vector<DdsFrame> outputs;
            for (const auto& retry : _resources.advance(tdmaFrame))
            {
                auto encoded = VdeTerMessageCodec::encode(retry);
                if (!encoded)
                    continue;
                DdsFrame control(frame);
                control.direction = FrameDirection::Down;
                control.primitive = "VDE.message.90.retry";
                control.payload = DlsCodec::encodeVdes(*encoded);
                outputs.push_back(std::move(control));
            }
            outputs.push_back(std::move(out));
            return outputs;
        }
        if (messages->size() == 1 &&
            ((*messages)[0].type == VdeTerMessageType::StartFragment ||
             (*messages)[0].type == VdeTerMessageType::ContinuationFragment ||
             (*messages)[0].type == VdeTerMessageType::EndFragment))
        {
            std::lock_guard<std::mutex> lock(_mutex);
            const auto tdmaFrame = static_cast<std::uint32_t>(frame.slot / 15);
            auto received = _sessions.accept((*messages)[0], tdmaFrame);
            if (!received.accepted)
                return {};
            std::vector<DdsFrame> outputs;
            auto ack =
                _sessions.acknowledgement((*messages)[0].sourceId, (*messages)[0].destinationId,
                                          (*messages)[0].sessionId, tdmaFrame);
            if (ack)
            {
                auto encoded = VdeTerMessageCodec::encode(*ack);
                if (encoded)
                {
                    DdsFrame control(frame);
                    control.direction = FrameDirection::Down;
                    control.primitive = "VDE.message.13";
                    control.payload = DlsCodec::encodeVdes(*encoded);
                    outputs.push_back(std::move(control));
                }
            }
            if (received.completedPayload)
            {
                out.primitive = "VDE.session.data";
                out.payload = std::move(*received.completedPayload);
                outputs.push_back(std::move(out));
            }
            return outputs;
        }
    }
    return {std::move(out)};
}

std::vector<DdsFrame> DlsService::processDown(const DdsFrame& frame)
{
    DdsFrame out(frame);
    if (frame.family == "VDE")
    {
        auto messages = VdeTerMessageCodec::decodePacket(frame.payload);
        if (messages && messages->size() == 1 &&
            (*messages)[0].type == VdeTerMessageType::ResourceRequest)
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _resources.begin((*messages)[0], static_cast<std::uint32_t>(frame.slot / 15));
        }
    }
    out.payload = frame.family == "AIS" ? DlsCodec::encodeAis(frame.payload)
                                        : DlsCodec::encodeVdes(frame.payload);
    return {std::move(out)};
}

bool DlsService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
