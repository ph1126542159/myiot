#pragma once
#include "VdeTerMessageCodec.h"
#include <cstdint>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
enum class VdeTerResourceState
{
    Idle,
    Requesting,
    Allocated,
    Active,
    Released,
    Delivered,
    Failed
};

struct VdeTerResourcePolicy
{
    std::uint16_t requestTimeoutFrames = 3;
    std::uint16_t inactivityTimeoutFrames = 25;
    std::uint8_t maximumRequestRetries = 3;
};

struct VdeTerResourceStatus
{
    VdeTerResourceState state = VdeTerResourceState::Idle;
    std::uint8_t logicalChannelTx = 255;
    std::uint8_t logicalChannelRx = 255;
    std::uint8_t linkId = 0;
    std::uint8_t sessionId = 0;
    std::uint32_t usableFromFrame = 0;
    std::uint8_t retries = 0;
};

class VdeTerResourceController
{
  public:
    explicit VdeTerResourceController(VdeTerResourcePolicy = {});
    bool begin(const VdeTerMessage& resourceRequest, std::uint32_t currentFrame);
    bool acceptAllocation(const VdeTerMessage&, std::uint32_t currentFrame);
    bool acceptAcknowledgement(const VdeTerMessage&, std::uint32_t currentFrame);
    bool noteActivity(std::uint32_t currentFrame);
    std::vector<VdeTerMessage> advance(std::uint32_t currentFrame);

    const VdeTerResourceStatus& status() const
    {
        return _status;
    }

  private:
    VdeTerResourcePolicy _policy;
    VdeTerResourceStatus _status;
    std::optional<VdeTerMessage> _request;
    std::uint32_t _deadlineFrame = 0;
};
} // namespace JNVDES100A::VDES
