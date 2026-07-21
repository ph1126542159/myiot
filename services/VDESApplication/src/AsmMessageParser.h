#pragma once
#include "MessageParser.h"

namespace JNVDES100A::VDES
{
struct AsmHeader
{
    std::uint8_t messageId = 0;
    bool retransmit = false;
    std::uint8_t repeatIndicator = 0;
    std::uint8_t sessionId = 0;
    std::uint32_t sourceId = 0;
};

struct AsmMitdmaState
{
    std::uint8_t transmitBlockCounter = 0;
    std::uint8_t blockIdentifier = 0;
    std::array<std::uint8_t, 3> slotIncrement{};
    std::array<std::uint8_t, 3> slotCount{};
};

struct AsmDataMessage
{
    AsmHeader header;
    std::optional<std::uint32_t> destinationId;
    std::optional<AisGeographicArea> geographicArea;
    std::optional<std::uint16_t> designatedAreaCode;
    std::optional<std::uint8_t> functionIdentifier;
    std::vector<std::uint8_t> applicationData;
    std::size_t applicationBitCount = 0;
    std::optional<AsmMitdmaState> mitdma;
};

struct AsmAcknowledgement
{
    AsmHeader header;
    std::uint32_t destinationId = 0;
    std::uint16_t nackMask = 0;
    std::uint8_t codingRateAdaptationRequest = 0;
    std::uint8_t channelQualityIndicator = 0;
};

struct AsmReservationBlock
{
    std::uint8_t channelSelection = 3;
    std::uint16_t offset = 0;
    std::uint8_t slotCount = 0;
    std::uint8_t timeoutMinutes = 0;
    std::uint8_t incrementCode = 0;
    std::uint16_t incrementSlots = 0;
};

struct AsmDataLinkManagement
{
    AsmHeader header;
    std::array<std::optional<AsmReservationBlock>, 8> reservations{};
};

class AsmMessageParser
{
  public:
    static std::optional<AsmHeader> parseHeader(const std::vector<std::uint8_t>&,
                                                std::size_t bitCount = 0);
    static std::optional<AsmDataMessage> parseDataMessage(const std::vector<std::uint8_t>&,
                                                          std::size_t bitCount = 0);
    static std::optional<AsmAcknowledgement> parseAcknowledgement(const std::vector<std::uint8_t>&,
                                                                  std::size_t bitCount = 0);
    static std::optional<AsmDataLinkManagement>
    parseDataLinkManagement(const std::vector<std::uint8_t>&, std::size_t bitCount = 0);
};
} // namespace JNVDES100A::VDES
