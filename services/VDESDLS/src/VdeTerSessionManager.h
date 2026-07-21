#pragma once
#include "VdeTerMessageCodec.h"
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

namespace JNVDES100A::VDES
{
struct VdeTerReceiveResult
{
    bool accepted = false;
    bool duplicate = false;
    std::optional<std::vector<std::uint8_t>> completedPayload;
};

class VdeTerSessionManager
{
  public:
    VdeTerReceiveResult accept(const VdeTerMessage&, std::uint32_t tdmaFrameIndex);
    std::optional<VdeTerMessage> acknowledgement(std::uint32_t remoteSourceId,
                                                 std::uint32_t localDestinationId,
                                                 std::uint8_t sessionId,
                                                 std::uint32_t latestTdmaFrame,
                                                 std::uint8_t channelQualityIndicator = 0) const;

    bool trackTransmission(std::uint32_t tdmaFrameIndex,
                           const std::vector<VdeTerMessage>& fragments);
    std::vector<VdeTerMessage> applyAcknowledgement(std::uint32_t latestTdmaFrame,
                                                    const VdeTerMessage& acknowledgement);

  private:
    using Key = std::tuple<std::uint32_t, std::uint32_t, std::uint8_t>;

    struct FrameState
    {
        std::uint8_t expected = 0;
        std::uint16_t received = 0;
    };

    struct ReceiveSession
    {
        std::uint8_t firstFragment = 0;
        std::optional<std::uint8_t> endOrdinal;
        std::map<std::uint8_t, std::vector<std::uint8_t>> fragments;
        std::map<std::uint32_t, FrameState> frames;
    };

    struct TransmitFrame
    {
        std::vector<VdeTerMessage> fragments;
    };

    std::map<Key, ReceiveSession> _receive;
    std::map<std::uint32_t, TransmitFrame> _transmitFrames;
};
} // namespace JNVDES100A::VDES
