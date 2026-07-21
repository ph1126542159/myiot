#include "VdeTerSessionManager.h"

namespace JNVDES100A::VDES
{
namespace
{
bool fragmentType(VdeTerMessageType type)
{
    return type == VdeTerMessageType::StartFragment ||
           type == VdeTerMessageType::ContinuationFragment ||
           type == VdeTerMessageType::EndFragment;
}

std::optional<std::uint8_t> framePosition(const VdeTerMessage& message)
{
    if (message.type == VdeTerMessageType::StartFragment)
        return 0;
    if (message.type == VdeTerMessageType::ContinuationFragment)
        return static_cast<std::uint8_t>(message.fragmentNumberInFrame - 1);
    if (message.type == VdeTerMessageType::EndFragment)
        return static_cast<std::uint8_t>(message.fragmentCount - 1);
    return std::nullopt;
}
} // namespace

VdeTerReceiveResult VdeTerSessionManager::accept(const VdeTerMessage& message,
                                                 std::uint32_t tdmaFrameIndex)
{
    VdeTerReceiveResult result;
    if (!fragmentType(message.type) || message.fragmentCount == 0 || message.fragmentCount > 14)
        return result;
    const auto position = framePosition(message);
    if (!position || *position >= message.fragmentCount)
        return result;
    const Key key{message.sourceId, message.destinationId, message.sessionId};
    if (message.type == VdeTerMessageType::StartFragment)
    {
        ReceiveSession session;
        session.firstFragment = message.fragmentNumber;
        _receive[key] = std::move(session);
    }
    auto sessionIt = _receive.find(key);
    if (sessionIt == _receive.end())
        return result;
    auto& session = sessionIt->second;
    auto& frame = session.frames[tdmaFrameIndex];
    if (frame.expected != 0 && frame.expected != message.fragmentCount)
    {
        _receive.erase(sessionIt);
        return result;
    }
    frame.expected = message.fragmentCount;
    const auto frameMask = static_cast<std::uint16_t>(1U << *position);
    const auto ordinal = static_cast<std::uint8_t>(message.fragmentNumber - session.firstFragment);
    auto existing = session.fragments.find(ordinal);
    if (existing != session.fragments.end())
    {
        if (existing->second != message.payload)
        {
            _receive.erase(sessionIt);
            return result;
        }
        result.accepted = true;
        result.duplicate = true;
        frame.received |= frameMask;
        return result;
    }
    session.fragments.emplace(ordinal, message.payload);
    frame.received |= frameMask;
    if (message.type == VdeTerMessageType::EndFragment ||
        (message.type == VdeTerMessageType::StartFragment && message.fragmentCount == 1 &&
         !message.continueResourceUsage))
        session.endOrdinal = ordinal;
    result.accepted = true;
    if (!session.endOrdinal)
        return result;
    std::vector<std::uint8_t> payload;
    for (unsigned i = 0; i <= *session.endOrdinal; ++i)
    {
        auto part = session.fragments.find(static_cast<std::uint8_t>(i));
        if (part == session.fragments.end())
            return result;
        payload.insert(payload.end(), part->second.begin(), part->second.end());
    }
    result.completedPayload = std::move(payload);
    return result;
}

std::optional<VdeTerMessage> VdeTerSessionManager::acknowledgement(
    std::uint32_t remoteSourceId, std::uint32_t localDestinationId, std::uint8_t sessionId,
    std::uint32_t latestTdmaFrame, std::uint8_t channelQualityIndicator) const
{
    const Key key{remoteSourceId, localDestinationId, sessionId};
    auto session = _receive.find(key);
    if (session == _receive.end())
        return std::nullopt;
    VdeTerMessage ack;
    ack.type = VdeTerMessageType::Acknowledgement;
    ack.sourceId = localDestinationId;
    ack.destinationId = remoteSourceId;
    ack.sessionId = sessionId;
    ack.channelQualityIndicator = channelQualityIndicator;
    for (std::size_t mask = 0; mask < ack.acknowledgementMasks.size(); ++mask)
    {
        const auto age = static_cast<std::uint32_t>(2 - mask);
        if (latestTdmaFrame < age)
            continue;
        auto frame = session->second.frames.find(latestTdmaFrame - age);
        if (frame == session->second.frames.end() || frame->second.expected == 0)
            continue;
        const auto expectedMask = static_cast<std::uint16_t>((1U << frame->second.expected) - 1U);
        ack.acknowledgementMasks[mask] = expectedMask & ~frame->second.received;
    }
    return ack;
}

bool VdeTerSessionManager::trackTransmission(std::uint32_t tdmaFrameIndex,
                                             const std::vector<VdeTerMessage>& fragments)
{
    if (fragments.empty() || fragments.size() > 14)
        return false;
    for (const auto& fragment : fragments)
        if (!fragmentType(fragment.type) || fragment.fragmentCount != fragments.size())
            return false;
    _transmitFrames[tdmaFrameIndex] = {fragments};
    return true;
}

std::vector<VdeTerMessage> VdeTerSessionManager::applyAcknowledgement(std::uint32_t latestTdmaFrame,
                                                                      const VdeTerMessage& ack)
{
    std::vector<VdeTerMessage> retransmit;
    if (ack.type != VdeTerMessageType::Acknowledgement)
        return retransmit;
    for (std::size_t mask = 0; mask < ack.acknowledgementMasks.size(); ++mask)
    {
        const auto age = static_cast<std::uint32_t>(2 - mask);
        if (latestTdmaFrame < age)
            continue;
        const auto frameIndex = latestTdmaFrame - age;
        auto frame = _transmitFrames.find(frameIndex);
        if (frame == _transmitFrames.end())
            continue;
        const auto nack = ack.acknowledgementMasks[mask];
        for (std::size_t position = 0; position < frame->second.fragments.size(); ++position)
            if ((nack >> position) & 1U)
                retransmit.push_back(frame->second.fragments[position]);
        if (nack == 0)
            _transmitFrames.erase(frame);
    }
    return retransmit;
}
} // namespace JNVDES100A::VDES
