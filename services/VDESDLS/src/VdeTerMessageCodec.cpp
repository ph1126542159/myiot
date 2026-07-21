#include "VdeTerMessageCodec.h"
#include <limits>

namespace JNVDES100A::VDES
{
namespace
{
void put16(std::vector<std::uint8_t>& out, std::uint16_t value)
{
    out.push_back(static_cast<std::uint8_t>(value >> 8));
    out.push_back(static_cast<std::uint8_t>(value));
}

void put32(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    out.push_back(static_cast<std::uint8_t>(value >> 24));
    out.push_back(static_cast<std::uint8_t>(value >> 16));
    out.push_back(static_cast<std::uint8_t>(value >> 8));
    out.push_back(static_cast<std::uint8_t>(value));
}

std::uint16_t get16(const std::vector<std::uint8_t>& in, std::size_t offset)
{
    return static_cast<std::uint16_t>((std::uint16_t(in[offset]) << 8) | in[offset + 1]);
}

std::uint32_t get32(const std::vector<std::uint8_t>& in, std::size_t offset)
{
    return (std::uint32_t(in[offset]) << 24) | (std::uint32_t(in[offset + 1]) << 16) |
           (std::uint32_t(in[offset + 2]) << 8) | in[offset + 3];
}

bool knownType(std::uint8_t value)
{
    switch (static_cast<VdeTerMessageType>(value))
    {
    case VdeTerMessageType::MediaAccessControl:
    case VdeTerMessageType::ResourceAllocation:
    case VdeTerMessageType::Acknowledgement:
    case VdeTerMessageType::BulletinStart:
    case VdeTerMessageType::BulletinContinuation:
    case VdeTerMessageType::BulletinEnd:
    case VdeTerMessageType::StartFragment:
    case VdeTerMessageType::ContinuationFragment:
    case VdeTerMessageType::EndFragment:
    case VdeTerMessageType::Padding:
    case VdeTerMessageType::ResourceRequest:
    case VdeTerMessageType::ShortDataAcknowledged:
    case VdeTerMessageType::ShortDataUnacknowledged:
        return true;
    }
    return false;
}

bool validFragmentCount(std::uint8_t count)
{
    return count >= 1 && count <= 14;
}
} // namespace

std::optional<std::vector<std::uint8_t>> VdeTerMessageCodec::encode(const VdeTerMessage& message)
{
    if (message.type == VdeTerMessageType::Padding)
        return std::vector<std::uint8_t>{static_cast<std::uint8_t>(message.type)};

    std::vector<std::uint8_t> body;
    switch (message.type)
    {
    case VdeTerMessageType::MediaAccessControl:
        if (message.priority != 0 || message.randomAccessSelectionInterval > 511 ||
            message.shortDataMessageLimit > 127)
            return std::nullopt;
        put32(body, message.sourceId);
        body.push_back(message.priority);
        put16(body, message.randomAccessSelectionInterval);
        body.push_back(message.shortDataMessageLimit);
        body.push_back(message.systemStatus);
        break;
    case VdeTerMessageType::ResourceAllocation:
        if (message.tdmaFrameDelay == 0)
            return std::nullopt;
        put32(body, message.sourceId);
        put32(body, message.destinationId);
        body.insert(body.end(),
                    {message.logicalChannelTx, message.logicalChannelRx, message.linkId,
                     message.tdmaFrameDelay, message.sessionId, message.channelQualityIndicator});
        break;
    case VdeTerMessageType::Acknowledgement:
        if (message.adaptiveCodingOrEndDelivery > 3 || message.powerSetting > 2)
            return std::nullopt;
        put32(body, message.sourceId);
        put32(body, message.destinationId);
        body.push_back(message.sessionId);
        for (auto mask : message.acknowledgementMasks)
            put16(body, mask);
        body.insert(body.end(), {message.channelQualityIndicator,
                                 message.adaptiveCodingOrEndDelivery, message.powerSetting});
        break;
    case VdeTerMessageType::ResourceRequest:
        if (message.priority != 0 || (message.terminalCapabilities & 0xffffffe0U) != 0 ||
            (message.terminalCapabilities & 0x0fU) > 2)
            return std::nullopt;
        put32(body, message.originalSourceId);
        put32(body, message.nodeSourceId);
        put32(body, message.nodeDestinationId);
        put32(body, message.originalDestinationId);
        body.push_back(message.priority);
        put32(body, message.terminalCapabilities);
        break;
    case VdeTerMessageType::ShortDataAcknowledged:
        if (message.destinationId == 0)
            return std::nullopt;
        put32(body, message.sourceId);
        body.push_back(message.sessionId);
        put32(body, message.destinationId);
        body.push_back(message.retransmissionNumber);
        body.insert(body.end(), message.payload.begin(), message.payload.end());
        break;
    case VdeTerMessageType::ShortDataUnacknowledged:
        put32(body, message.sourceId);
        body.push_back(message.sessionId);
        put32(body, message.destinationId);
        body.insert(body.end(), message.payload.begin(), message.payload.end());
        break;
    case VdeTerMessageType::BulletinStart:
        if (message.serviceCapability > 2 || message.fragmentCount == 0 ||
            message.fragmentCount > 6)
            return std::nullopt;
        put32(body, message.sourceId);
        body.insert(body.end(), {message.controlStationId, message.serviceCapability});
        put16(body, message.bulletinBoardVersion);
        body.push_back(message.fragmentCount);
        body.insert(body.end(), message.payload.begin(), message.payload.end());
        break;
    case VdeTerMessageType::BulletinContinuation:
    case VdeTerMessageType::BulletinEnd:
        put32(body, message.sourceId);
        body.push_back(message.controlStationId);
        put16(body, message.bulletinBoardVersion);
        body.push_back(message.fragmentNumber);
        body.insert(body.end(), message.payload.begin(), message.payload.end());
        break;
    case VdeTerMessageType::StartFragment:
    case VdeTerMessageType::EndFragment:
        if (!validFragmentCount(message.fragmentCount))
            return std::nullopt;
        put32(body, message.sourceId);
        body.push_back(message.sessionId);
        put32(body, message.destinationId);
        body.insert(body.end(), {message.fragmentCount, message.fragmentNumber,
                                 static_cast<std::uint8_t>(message.continueResourceUsage)});
        body.insert(body.end(), message.payload.begin(), message.payload.end());
        break;
    case VdeTerMessageType::ContinuationFragment:
        if (!validFragmentCount(message.fragmentCount) || message.fragmentNumberInFrame < 2 ||
            message.fragmentNumberInFrame > 13)
            return std::nullopt;
        put32(body, message.sourceId);
        body.push_back(message.sessionId);
        put32(body, message.destinationId);
        body.insert(body.end(),
                    {message.fragmentCount, message.fragmentNumberInFrame, message.fragmentNumber});
        body.insert(body.end(), message.payload.begin(), message.payload.end());
        break;
    case VdeTerMessageType::Padding:
        break;
    }
    if (body.size() + 3 > std::numeric_limits<std::uint16_t>::max())
        return std::nullopt;
    std::vector<std::uint8_t> out{static_cast<std::uint8_t>(message.type)};
    put16(out, static_cast<std::uint16_t>(body.size() + 3));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

std::optional<VdeTerMessage> VdeTerMessageCodec::decode(const std::vector<std::uint8_t>& in)
{
    if (in.empty() || !knownType(in[0]))
        return std::nullopt;
    VdeTerMessage out;
    out.type = static_cast<VdeTerMessageType>(in[0]);
    if (out.type == VdeTerMessageType::Padding)
        return in.size() == 1 ? std::optional<VdeTerMessage>(out) : std::nullopt;
    if (in.size() < 3 || get16(in, 1) != in.size())
        return std::nullopt;

    switch (out.type)
    {
    case VdeTerMessageType::MediaAccessControl:
        if (in.size() != 12)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.priority = in[7];
        out.randomAccessSelectionInterval = get16(in, 8);
        out.shortDataMessageLimit = in[10];
        out.systemStatus = in[11];
        if (out.priority != 0 || out.randomAccessSelectionInterval > 511 ||
            out.shortDataMessageLimit > 127)
            return std::nullopt;
        break;
    case VdeTerMessageType::ResourceAllocation:
        if (in.size() != 17)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.destinationId = get32(in, 7);
        out.logicalChannelTx = in[11];
        out.logicalChannelRx = in[12];
        out.linkId = in[13];
        out.tdmaFrameDelay = in[14];
        out.sessionId = in[15];
        out.channelQualityIndicator = in[16];
        if (out.tdmaFrameDelay == 0)
            return std::nullopt;
        break;
    case VdeTerMessageType::Acknowledgement:
        if (in.size() != 21)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.destinationId = get32(in, 7);
        out.sessionId = in[11];
        for (std::size_t i = 0; i < 3; ++i)
            out.acknowledgementMasks[i] = get16(in, 12 + i * 2);
        out.channelQualityIndicator = in[18];
        out.adaptiveCodingOrEndDelivery = in[19];
        out.powerSetting = in[20];
        if (out.adaptiveCodingOrEndDelivery > 3 || out.powerSetting > 2)
            return std::nullopt;
        break;
    case VdeTerMessageType::ResourceRequest:
        if (in.size() != 24)
            return std::nullopt;
        out.originalSourceId = get32(in, 3);
        out.nodeSourceId = get32(in, 7);
        out.nodeDestinationId = get32(in, 11);
        out.originalDestinationId = get32(in, 15);
        out.priority = in[19];
        out.terminalCapabilities = get32(in, 20);
        if (out.priority != 0 || (out.terminalCapabilities & 0xffffffe0U) != 0 ||
            (out.terminalCapabilities & 0x0fU) > 2)
            return std::nullopt;
        break;
    case VdeTerMessageType::ShortDataAcknowledged:
        if (in.size() < 13)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.sessionId = in[7];
        out.destinationId = get32(in, 8);
        out.retransmissionNumber = in[12];
        if (out.destinationId == 0)
            return std::nullopt;
        out.payload.assign(in.begin() + 13, in.end());
        break;
    case VdeTerMessageType::ShortDataUnacknowledged:
        if (in.size() < 12)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.sessionId = in[7];
        out.destinationId = get32(in, 8);
        out.payload.assign(in.begin() + 12, in.end());
        break;
    case VdeTerMessageType::BulletinStart:
        if (in.size() < 12)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.controlStationId = in[7];
        out.serviceCapability = in[8];
        out.bulletinBoardVersion = get16(in, 9);
        out.fragmentCount = in[11];
        if (out.serviceCapability > 2 || out.fragmentCount == 0 || out.fragmentCount > 6)
            return std::nullopt;
        out.payload.assign(in.begin() + 12, in.end());
        break;
    case VdeTerMessageType::BulletinContinuation:
    case VdeTerMessageType::BulletinEnd:
        if (in.size() < 11)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.controlStationId = in[7];
        out.bulletinBoardVersion = get16(in, 8);
        out.fragmentNumber = in[10];
        out.payload.assign(in.begin() + 11, in.end());
        break;
    case VdeTerMessageType::StartFragment:
    case VdeTerMessageType::EndFragment:
        if (in.size() < 15)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.sessionId = in[7];
        out.destinationId = get32(in, 8);
        out.fragmentCount = in[12];
        out.fragmentNumber = in[13];
        out.continueResourceUsage = in[14] != 0;
        if (!validFragmentCount(out.fragmentCount) || in[14] > 1)
            return std::nullopt;
        out.payload.assign(in.begin() + 15, in.end());
        break;
    case VdeTerMessageType::ContinuationFragment:
        if (in.size() < 15)
            return std::nullopt;
        out.sourceId = get32(in, 3);
        out.sessionId = in[7];
        out.destinationId = get32(in, 8);
        out.fragmentCount = in[12];
        out.fragmentNumberInFrame = in[13];
        out.fragmentNumber = in[14];
        if (!validFragmentCount(out.fragmentCount) || out.fragmentNumberInFrame < 2 ||
            out.fragmentNumberInFrame > 13)
            return std::nullopt;
        out.payload.assign(in.begin() + 15, in.end());
        break;
    case VdeTerMessageType::Padding:
        break;
    }
    return out;
}

std::optional<std::vector<VdeTerMessage>>
VdeTerMessageCodec::decodePacket(const std::vector<std::uint8_t>& packet)
{
    std::vector<VdeTerMessage> messages;
    std::size_t offset = 0;
    while (offset < packet.size())
    {
        std::size_t length = 1;
        if (packet[offset] != static_cast<std::uint8_t>(VdeTerMessageType::Padding))
        {
            if (packet.size() - offset < 3)
                return std::nullopt;
            length = get16(packet, offset + 1);
            if (length < 3 || length > packet.size() - offset)
                return std::nullopt;
        }
        std::vector<std::uint8_t> encoded(packet.begin() + offset,
                                          packet.begin() + offset + length);
        auto message = decode(encoded);
        if (!message)
            return std::nullopt;
        messages.push_back(std::move(*message));
        offset += length;
    }
    return messages;
}
} // namespace JNVDES100A::VDES
