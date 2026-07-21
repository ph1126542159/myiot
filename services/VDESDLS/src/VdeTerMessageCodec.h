#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
enum class VdeTerMessageType : std::uint8_t
{
    MediaAccessControl = 0,
    ResourceAllocation = 4,
    Acknowledgement = 13,
    BulletinStart = 20,
    BulletinContinuation = 21,
    BulletinEnd = 22,
    StartFragment = 74,
    ContinuationFragment = 75,
    EndFragment = 76,
    Padding = 81,
    ResourceRequest = 90,
    ShortDataAcknowledged = 92,
    ShortDataUnacknowledged = 93
};

struct VdeTerMessage
{
    VdeTerMessageType type = VdeTerMessageType::Padding;
    std::uint32_t sourceId = 0;
    std::uint32_t destinationId = 0;
    std::uint32_t originalSourceId = 0;
    std::uint32_t nodeSourceId = 0;
    std::uint32_t nodeDestinationId = 0;
    std::uint32_t originalDestinationId = 0;
    std::uint32_t terminalCapabilities = 0;
    std::uint8_t priority = 0;
    std::uint8_t sessionId = 0;
    std::uint8_t logicalChannelTx = 255;
    std::uint8_t logicalChannelRx = 255;
    std::uint8_t linkId = 0;
    std::uint8_t tdmaFrameDelay = 1;
    std::uint8_t channelQualityIndicator = 0;
    std::array<std::uint16_t, 3> acknowledgementMasks{};
    std::uint8_t adaptiveCodingOrEndDelivery = 0;
    std::uint8_t powerSetting = 0;
    std::uint16_t randomAccessSelectionInterval = 0;
    std::uint8_t shortDataMessageLimit = 0;
    std::uint8_t systemStatus = 0;
    std::uint8_t retransmissionNumber = 0;
    std::uint8_t controlStationId = 0;
    std::uint8_t serviceCapability = 0;
    std::uint16_t bulletinBoardVersion = 0;
    std::uint8_t fragmentCount = 0;
    std::uint8_t fragmentNumberInFrame = 0;
    std::uint8_t fragmentNumber = 0;
    bool continueResourceUsage = false;
    std::vector<std::uint8_t> payload;
};

class VdeTerMessageCodec
{
  public:
    static std::optional<std::vector<std::uint8_t>> encode(const VdeTerMessage&);
    static std::optional<VdeTerMessage> decode(const std::vector<std::uint8_t>&);
    static std::optional<std::vector<VdeTerMessage>>
    decodePacket(const std::vector<std::uint8_t>& packetWithoutCrc);
};
} // namespace JNVDES100A::VDES
