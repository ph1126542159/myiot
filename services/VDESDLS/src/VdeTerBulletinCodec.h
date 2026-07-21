#pragma once
#include "VDES/VdeTerRuntimeConfiguration.h"
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
struct VdeTerLogicalChannel
{
    std::uint8_t function = 0;
    bool repeat = false;
    std::uint8_t durationSlots = 0;
};

struct VdeTerPhysicalChannel
{
    std::uint8_t number = 0;
    std::uint16_t frequencyChannel = 0;
    std::uint8_t bandwidth = 2;
    bool mobileTransmit = false;
    std::uint16_t randomAccessSelectionInterval = 0;
    std::uint8_t shortDataMessageLimit = 0;
    std::array<std::vector<VdeTerLogicalChannel>, 6> tdmaChannels;
};

struct VdeTerServiceArea
{
    double northEastLongitudeDegrees = 0;
    double northEastLatitudeDegrees = 0;
    double southWestLongitudeDegrees = 0;
    double southWestLatitudeDegrees = 0;
    std::uint8_t priority = 0;
};

struct VdeTerBulletinPayload
{
    std::uint32_t startTimeSecondsSince2000 = 0;
    std::uint16_t validityMinutes = 0;
    std::uint8_t tdmaFrameSizeHexslots = 15;
    std::vector<VdeTerPhysicalChannel> physicalChannels;
    std::uint8_t modulationCodingProtocolVersion = 0;
    VdeTerServiceArea serviceArea;
    std::array<std::uint8_t, 6> certificateFingerprint{};
    std::array<std::uint8_t, 64> authenticationSequence{};
};

class VdeTerBulletinCodec
{
  public:
    class Authenticator
    {
      public:
        virtual ~Authenticator() = default;
        virtual bool verify(const std::vector<std::uint8_t>& authenticatedBytes,
                            const std::array<std::uint8_t, 6>& certificateFingerprint,
                            const std::array<std::uint8_t, 64>& authenticationSequence) const = 0;
    };

    static std::optional<std::vector<std::uint8_t>> encode(const VdeTerBulletinPayload&);
    static std::optional<VdeTerBulletinPayload> decode(const std::vector<std::uint8_t>&);
    static std::optional<VdeTerRuntimeConfiguration>
    authenticatedRuntimeConfiguration(const std::vector<std::uint8_t>&, const Authenticator&);
};
} // namespace JNVDES100A::VDES
