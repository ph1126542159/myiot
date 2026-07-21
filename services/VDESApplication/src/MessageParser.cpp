#include "MessageParser.h"

namespace JNVDES100A::VDES
{
namespace
{
std::uint32_t bits(const std::vector<std::uint8_t>& b, std::size_t start, std::size_t count)
{
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        auto p = start + i;
        v = (v << 1) | ((b[p / 8] >> (7 - (p % 8))) & 1U);
    }
    return v;
}

std::int32_t signedBits(const std::vector<std::uint8_t>& b, std::size_t start, std::size_t count)
{
    const auto raw = bits(b, start, count);
    const auto sign = std::uint32_t(1) << (count - 1);
    return static_cast<std::int32_t>((raw ^ sign) - sign);
}

std::optional<double> coordinate(std::int32_t raw, std::int32_t unavailable)
{
    if (raw == unavailable)
        return std::nullopt;
    return static_cast<double>(raw) / 600000.0;
}

std::optional<double> coarseCoordinate(std::int32_t raw, std::int32_t unavailable)
{
    if (raw == unavailable)
        return std::nullopt;
    return static_cast<double>(raw) / 600.0;
}

std::string sixBitText(const std::vector<std::uint8_t>& payload, std::size_t start,
                       std::size_t count)
{
    std::string text;
    text.reserve(count / 6);
    for (std::size_t i = 0; i < count; i += 6)
    {
        const auto value = static_cast<unsigned char>(bits(payload, start + i, 6));
        text.push_back(static_cast<char>(value < 32 ? value + 64 : value));
    }
    while (!text.empty() && (text.back() == '@' || text.back() == ' '))
        text.pop_back();
    return text;
}

std::vector<std::uint8_t> bitSlice(const std::vector<std::uint8_t>& payload, std::size_t start,
                                   std::size_t count)
{
    std::vector<std::uint8_t> out((count + 7) / 8, 0);
    for (std::size_t i = 0; i < count; ++i)
        if ((payload[(start + i) / 8] >> (7 - ((start + i) % 8))) & 1U)
            out[i / 8] |= std::uint8_t(1U << (7 - (i % 8)));
    return out;
}

std::size_t effectiveBitCount(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    return bitCount == 0 ? payload.size() * 8 : std::min(bitCount, payload.size() * 8);
}
} // namespace

std::optional<AisHeader> MessageParser::parseAisHeader(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 38)
        return std::nullopt;
    return AisHeader{static_cast<std::uint8_t>(bits(payload, 0, 6)),
                     static_cast<std::uint8_t>(bits(payload, 6, 2)), bits(payload, 8, 30)};
}

std::optional<AisPositionReport>
MessageParser::parsePositionReport(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 168)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType < 1 || header->messageType > 3)
        return std::nullopt;
    AisPositionReport out;
    out.header = *header;
    out.navigationalStatus = static_cast<std::uint8_t>(bits(payload, 38, 4));
    out.rateOfTurn = static_cast<std::int8_t>(signedBits(payload, 42, 8));
    out.speedOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 50, 10));
    out.positionAccuracy = bits(payload, 60, 1) != 0;
    out.longitudeDegrees = coordinate(signedBits(payload, 61, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 89, 27), 54600000);
    out.courseOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 116, 12));
    out.trueHeadingDegrees = static_cast<std::uint16_t>(bits(payload, 128, 9));
    out.utcSecond = static_cast<std::uint8_t>(bits(payload, 137, 6));
    out.raim = bits(payload, 148, 1) != 0;
    out.communicationState = bits(payload, 149, 19);
    return out;
}

std::optional<AisClassBPositionReport>
MessageParser::parseClassBPositionReport(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 168)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 18)
        return std::nullopt;
    AisClassBPositionReport out;
    out.header = *header;
    out.speedOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 46, 10));
    out.positionAccuracy = bits(payload, 56, 1) != 0;
    out.longitudeDegrees = coordinate(signedBits(payload, 57, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 85, 27), 54600000);
    out.courseOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 112, 12));
    out.trueHeadingDegrees = static_cast<std::uint16_t>(bits(payload, 124, 9));
    out.utcSecond = static_cast<std::uint8_t>(bits(payload, 133, 6));
    out.csUnit = bits(payload, 141, 1) != 0;
    out.displayAvailable = bits(payload, 142, 1) != 0;
    out.dscAvailable = bits(payload, 143, 1) != 0;
    out.wholeBand = bits(payload, 144, 1) != 0;
    out.message22Management = bits(payload, 145, 1) != 0;
    out.assignedMode = bits(payload, 146, 1) != 0;
    out.raim = bits(payload, 147, 1) != 0;
    out.itdmaCommunicationState = bits(payload, 148, 1) != 0;
    out.communicationState = bits(payload, 149, 19);
    return out;
}

std::optional<AisDataLinkManagement>
MessageParser::parseDataLinkManagement(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 160)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 20)
        return std::nullopt;
    AisDataLinkManagement out;
    out.header = *header;
    for (std::size_t i = 0; i < out.reservations.size(); ++i)
    {
        const auto start = 40 + i * 30;
        AisReservationBlock block;
        block.offset = static_cast<std::uint16_t>(bits(payload, start, 12));
        block.slotCount = static_cast<std::uint8_t>(bits(payload, start + 12, 4));
        block.timeoutMinutes = static_cast<std::uint8_t>(bits(payload, start + 16, 3));
        block.increment = static_cast<std::uint16_t>(bits(payload, start + 19, 11));
        if (block.offset != 0 || block.slotCount != 0 || block.timeoutMinutes != 0 ||
            block.increment != 0)
            out.reservations[i] = block;
    }
    return out;
}

std::optional<AisStaticVoyageData>
MessageParser::parseStaticVoyageData(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 424)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 5)
        return std::nullopt;
    AisStaticVoyageData out;
    out.header = *header;
    out.aisVersion = static_cast<std::uint8_t>(bits(payload, 38, 2));
    out.imoNumber = bits(payload, 40, 30);
    out.callSign = sixBitText(payload, 70, 42);
    out.vesselName = sixBitText(payload, 112, 120);
    out.shipType = static_cast<std::uint8_t>(bits(payload, 232, 8));
    out.dimensionToBow = static_cast<std::uint16_t>(bits(payload, 240, 9));
    out.dimensionToStern = static_cast<std::uint16_t>(bits(payload, 249, 9));
    out.dimensionToPort = static_cast<std::uint8_t>(bits(payload, 258, 6));
    out.dimensionToStarboard = static_cast<std::uint8_t>(bits(payload, 264, 6));
    out.positionFixType = static_cast<std::uint8_t>(bits(payload, 270, 4));
    out.etaMonth = static_cast<std::uint8_t>(bits(payload, 274, 4));
    out.etaDay = static_cast<std::uint8_t>(bits(payload, 278, 5));
    out.etaHour = static_cast<std::uint8_t>(bits(payload, 283, 5));
    out.etaMinute = static_cast<std::uint8_t>(bits(payload, 288, 6));
    out.draughtTenthsMetre = static_cast<std::uint8_t>(bits(payload, 294, 8));
    out.destination = sixBitText(payload, 302, 120);
    out.dteNotAvailable = bits(payload, 422, 1) != 0;
    return out;
}

std::optional<AisBinaryMessage>
MessageParser::parseBinaryMessage(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || (header->messageType != 6 && header->messageType != 8))
        return std::nullopt;

    const bool addressed = header->messageType == 6;
    const std::size_t binaryStart = addressed ? 72 : 40;
    if (length < binaryStart + 16)
        return std::nullopt;

    AisBinaryMessage out;
    out.header = *header;
    if (addressed)
    {
        out.sequenceNumber = static_cast<std::uint8_t>(bits(payload, 38, 2));
        out.destinationMmsi = bits(payload, 40, 30);
        out.retransmit = bits(payload, 70, 1) != 0;
    }
    out.designatedAreaCode = static_cast<std::uint16_t>(bits(payload, binaryStart, 10));
    out.functionIdentifier = static_cast<std::uint8_t>(bits(payload, binaryStart + 10, 6));
    out.applicationBitCount = length - binaryStart - 16;
    out.applicationData = bitSlice(payload, binaryStart + 16, out.applicationBitCount);
    return out;
}

std::optional<AisAcknowledgement>
MessageParser::parseAcknowledgement(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || (header->messageType != 7 && header->messageType != 13) || length < 72)
        return std::nullopt;

    AisAcknowledgement out;
    out.header = *header;
    const auto count = std::min<std::size_t>(4, (length - 40) / 32);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto start = 40 + i * 32;
        out.acknowledgements[i] = AisAcknowledgementUnit{
            bits(payload, start, 30), static_cast<std::uint8_t>(bits(payload, start + 30, 2))};
    }
    return out;
}

std::optional<AisSafetyText>
MessageParser::parseSafetyText(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || (header->messageType != 12 && header->messageType != 14))
        return std::nullopt;

    const bool addressed = header->messageType == 12;
    const std::size_t textStart = addressed ? 72 : 40;
    if (length < textStart || (length - textStart) % 6 != 0)
        return std::nullopt;

    AisSafetyText out;
    out.header = *header;
    if (addressed)
    {
        out.sequenceNumber = static_cast<std::uint8_t>(bits(payload, 38, 2));
        out.destinationMmsi = bits(payload, 40, 30);
        out.retransmit = bits(payload, 70, 1) != 0;
    }
    out.text = sixBitText(payload, textStart, length - textStart);
    return out;
}

std::optional<AisStaticDataReport>
MessageParser::parseStaticDataReport(const std::vector<std::uint8_t>& payload)
{
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 24 || payload.size() * 8 < 160)
        return std::nullopt;

    AisStaticDataReport out;
    out.header = *header;
    out.partNumber = static_cast<std::uint8_t>(bits(payload, 38, 2));
    if (out.partNumber == 0)
    {
        out.vesselName = sixBitText(payload, 40, 120);
        return out;
    }
    if (out.partNumber != 1 || payload.size() * 8 < 168)
        return std::nullopt;
    out.shipType = static_cast<std::uint8_t>(bits(payload, 40, 8));
    out.vendorId = sixBitText(payload, 48, 42);
    out.callSign = sixBitText(payload, 90, 42);
    out.dimensionToBow = static_cast<std::uint16_t>(bits(payload, 132, 9));
    out.dimensionToStern = static_cast<std::uint16_t>(bits(payload, 141, 9));
    out.dimensionToPort = static_cast<std::uint8_t>(bits(payload, 150, 6));
    out.dimensionToStarboard = static_cast<std::uint8_t>(bits(payload, 156, 6));
    return out;
}

std::optional<AisAircraftPositionReport>
MessageParser::parseAircraftPositionReport(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 168)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 9)
        return std::nullopt;
    AisAircraftPositionReport out;
    out.header = *header;
    out.altitudeMetres = static_cast<std::uint16_t>(bits(payload, 38, 12));
    out.speedOverGroundKnots = static_cast<std::uint16_t>(bits(payload, 50, 10));
    out.positionAccuracy = bits(payload, 60, 1) != 0;
    out.longitudeDegrees = coordinate(signedBits(payload, 61, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 89, 27), 54600000);
    out.courseOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 116, 12));
    out.utcSecond = static_cast<std::uint8_t>(bits(payload, 128, 6));
    out.barometricAltitude = bits(payload, 134, 1) != 0;
    out.dteNotAvailable = bits(payload, 142, 1) != 0;
    out.assignedMode = bits(payload, 146, 1) != 0;
    out.raim = bits(payload, 147, 1) != 0;
    out.itdmaCommunicationState = bits(payload, 148, 1) != 0;
    out.communicationState = bits(payload, 149, 19);
    return out;
}

std::optional<AisUtcInquiry>
MessageParser::parseUtcInquiry(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 72)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 10)
        return std::nullopt;
    return AisUtcInquiry{*header, bits(payload, 40, 30)};
}

std::optional<AisUtcDateResponse>
MessageParser::parseUtcDateResponse(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 168)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || (header->messageType != 4 && header->messageType != 11))
        return std::nullopt;
    AisUtcDateResponse out;
    out.header = *header;
    out.year = static_cast<std::uint16_t>(bits(payload, 38, 14));
    out.month = static_cast<std::uint8_t>(bits(payload, 52, 4));
    out.day = static_cast<std::uint8_t>(bits(payload, 56, 5));
    out.hour = static_cast<std::uint8_t>(bits(payload, 61, 5));
    out.minute = static_cast<std::uint8_t>(bits(payload, 66, 6));
    out.second = static_cast<std::uint8_t>(bits(payload, 72, 6));
    out.positionAccuracy = bits(payload, 78, 1) != 0;
    out.longitudeDegrees = coordinate(signedBits(payload, 79, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 107, 27), 54600000);
    out.positionFixType = static_cast<std::uint8_t>(bits(payload, 134, 4));
    out.transmitSatelliteMessage27 = bits(payload, 138, 1) != 0;
    out.raim = bits(payload, 148, 1) != 0;
    out.communicationState = bits(payload, 149, 19);
    return out;
}

std::optional<AisInterrogation>
MessageParser::parseInterrogation(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 15 || (length != 88 && length != 110 && length != 160))
        return std::nullopt;

    AisInterrogation out;
    out.header = *header;
    AisInterrogatedStation first;
    first.destinationMmsi = bits(payload, 40, 30);
    first.requests[0] = AisInterrogationRequest{static_cast<std::uint8_t>(bits(payload, 70, 6)),
                                                static_cast<std::uint16_t>(bits(payload, 76, 12))};
    if (length >= 110)
    {
        const auto messageType = static_cast<std::uint8_t>(bits(payload, 90, 6));
        const auto slotOffset = static_cast<std::uint16_t>(bits(payload, 96, 12));
        if (messageType != 0 || slotOffset != 0)
            first.requests[1] = AisInterrogationRequest{messageType, slotOffset};
    }
    out.stations[0] = first;
    if (length == 160)
    {
        AisInterrogatedStation second;
        second.destinationMmsi = bits(payload, 110, 30);
        second.requests[0] =
            AisInterrogationRequest{static_cast<std::uint8_t>(bits(payload, 140, 6)),
                                    static_cast<std::uint16_t>(bits(payload, 146, 12))};
        out.stations[1] = second;
    }
    return out;
}

std::optional<AisAssignedModeCommand>
MessageParser::parseAssignedModeCommand(const std::vector<std::uint8_t>& payload,
                                        std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 16 || (length != 96 && length != 144))
        return std::nullopt;

    AisAssignedModeCommand out;
    out.header = *header;
    out.assignments[0] = AisAssignedModeEntry{bits(payload, 40, 30),
                                              static_cast<std::uint16_t>(bits(payload, 70, 12)),
                                              static_cast<std::uint16_t>(bits(payload, 82, 10))};
    if (length == 144)
        out.assignments[1] = AisAssignedModeEntry{
            bits(payload, 92, 30), static_cast<std::uint16_t>(bits(payload, 122, 12)),
            static_cast<std::uint16_t>(bits(payload, 134, 10))};
    return out;
}

std::optional<AisDgnssBroadcast>
MessageParser::parseDgnssBroadcast(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 17 || length < 80 || length > 816)
        return std::nullopt;

    AisDgnssBroadcast out;
    out.header = *header;
    out.longitudeDegrees = coarseCoordinate(signedBits(payload, 40, 18), 108600);
    out.latitudeDegrees = coarseCoordinate(signedBits(payload, 58, 17), 54600);
    if (length == 80)
        return out;
    if (length < 120)
        return std::nullopt;

    AisDgnssCorrection correction;
    correction.messageType = static_cast<std::uint8_t>(bits(payload, 80, 6));
    correction.stationId = static_cast<std::uint16_t>(bits(payload, 86, 10));
    correction.zCount = static_cast<std::uint16_t>(bits(payload, 96, 13));
    correction.sequenceNumber = static_cast<std::uint8_t>(bits(payload, 109, 3));
    const auto wordCount = static_cast<std::uint8_t>(bits(payload, 112, 5));
    correction.health = static_cast<std::uint8_t>(bits(payload, 117, 3));
    if (wordCount > 29 || length != 120 + std::size_t(wordCount) * 24)
        return std::nullopt;
    correction.dataWords.reserve(wordCount);
    for (std::size_t i = 0; i < wordCount; ++i)
        correction.dataWords.push_back(bits(payload, 120 + i * 24, 24));
    out.correction = std::move(correction);
    return out;
}

std::optional<AisExtendedClassBPositionReport>
MessageParser::parseExtendedClassBPositionReport(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 312)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 19)
        return std::nullopt;

    AisExtendedClassBPositionReport out;
    out.header = *header;
    out.speedOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 46, 10));
    out.positionAccuracy = bits(payload, 56, 1) != 0;
    out.longitudeDegrees = coordinate(signedBits(payload, 57, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 85, 27), 54600000);
    out.courseOverGroundTenths = static_cast<std::uint16_t>(bits(payload, 112, 12));
    out.trueHeadingDegrees = static_cast<std::uint16_t>(bits(payload, 124, 9));
    out.utcSecond = static_cast<std::uint8_t>(bits(payload, 133, 6));
    out.vesselName = sixBitText(payload, 143, 120);
    out.shipType = static_cast<std::uint8_t>(bits(payload, 263, 8));
    out.dimensionToBow = static_cast<std::uint16_t>(bits(payload, 271, 9));
    out.dimensionToStern = static_cast<std::uint16_t>(bits(payload, 280, 9));
    out.dimensionToPort = static_cast<std::uint8_t>(bits(payload, 289, 6));
    out.dimensionToStarboard = static_cast<std::uint8_t>(bits(payload, 295, 6));
    out.positionFixType = static_cast<std::uint8_t>(bits(payload, 301, 4));
    out.raim = bits(payload, 305, 1) != 0;
    out.dteNotAvailable = bits(payload, 306, 1) != 0;
    out.assignedMode = bits(payload, 307, 1) != 0;
    return out;
}

std::optional<AisAidToNavigationReport>
MessageParser::parseAidToNavigationReport(const std::vector<std::uint8_t>& payload,
                                          std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 21 || length < 272 || length > 360)
        return std::nullopt;
    const auto extensionBits = ((length - 272) / 6) * 6;
    if (extensionBits > 84)
        return std::nullopt;

    AisAidToNavigationReport out;
    out.header = *header;
    out.aidType = static_cast<std::uint8_t>(bits(payload, 38, 5));
    out.name = sixBitText(payload, 43, 120);
    out.positionAccuracy = bits(payload, 163, 1) != 0;
    out.longitudeDegrees = coordinate(signedBits(payload, 164, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 192, 27), 54600000);
    out.dimensionToBow = static_cast<std::uint16_t>(bits(payload, 219, 9));
    out.dimensionToStern = static_cast<std::uint16_t>(bits(payload, 228, 9));
    out.dimensionToPort = static_cast<std::uint8_t>(bits(payload, 237, 6));
    out.dimensionToStarboard = static_cast<std::uint8_t>(bits(payload, 243, 6));
    out.positionFixType = static_cast<std::uint8_t>(bits(payload, 249, 4));
    out.utcSecond = static_cast<std::uint8_t>(bits(payload, 253, 6));
    out.offPosition = bits(payload, 259, 1) != 0;
    out.status = static_cast<std::uint8_t>(bits(payload, 260, 8));
    out.raim = bits(payload, 268, 1) != 0;
    out.virtualAid = bits(payload, 269, 1) != 0;
    out.assignedMode = bits(payload, 270, 1) != 0;
    if (extensionBits != 0)
        out.nameExtension = sixBitText(payload, 272, extensionBits);
    return out;
}

std::optional<AisChannelManagement>
MessageParser::parseChannelManagement(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 168)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 22)
        return std::nullopt;

    AisChannelManagement out;
    out.header = *header;
    out.channelA = static_cast<std::uint16_t>(bits(payload, 40, 12));
    out.channelB = static_cast<std::uint16_t>(bits(payload, 52, 12));
    out.txRxMode = static_cast<std::uint8_t>(bits(payload, 64, 4));
    out.lowPower = bits(payload, 68, 1) != 0;
    out.addressed = bits(payload, 139, 1) != 0;
    const auto first18 = bits(payload, 69, 18);
    const auto first17 = bits(payload, 87, 17);
    const auto second18 = bits(payload, 104, 18);
    const auto second17 = bits(payload, 122, 17);
    if (out.addressed)
    {
        out.destinationMmsi[0] = (first18 << 12) | (first17 >> 5);
        out.destinationMmsi[1] = (second18 << 12) | (second17 >> 5);
    }
    else
    {
        out.area.northEastLongitudeDegrees = coarseCoordinate(signedBits(payload, 69, 18), 108600);
        out.area.northEastLatitudeDegrees = coarseCoordinate(signedBits(payload, 87, 17), 54600);
        out.area.southWestLongitudeDegrees = coarseCoordinate(signedBits(payload, 104, 18), 108600);
        out.area.southWestLatitudeDegrees = coarseCoordinate(signedBits(payload, 122, 17), 54600);
    }
    out.channelABandwidth = bits(payload, 140, 1) != 0;
    out.channelBBandwidth = bits(payload, 141, 1) != 0;
    out.transitionalZoneSize = static_cast<std::uint8_t>(bits(payload, 142, 3));
    return out;
}

std::optional<AisGroupAssignment>
MessageParser::parseGroupAssignment(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 160)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 23)
        return std::nullopt;

    AisGroupAssignment out;
    out.header = *header;
    out.area.northEastLongitudeDegrees = coarseCoordinate(signedBits(payload, 40, 18), 108600);
    out.area.northEastLatitudeDegrees = coarseCoordinate(signedBits(payload, 58, 17), 54600);
    out.area.southWestLongitudeDegrees = coarseCoordinate(signedBits(payload, 75, 18), 108600);
    out.area.southWestLatitudeDegrees = coarseCoordinate(signedBits(payload, 93, 17), 54600);
    out.stationType = static_cast<std::uint8_t>(bits(payload, 110, 4));
    out.shipType = static_cast<std::uint8_t>(bits(payload, 114, 8));
    out.txRxMode = static_cast<std::uint8_t>(bits(payload, 144, 2));
    out.reportingInterval = static_cast<std::uint8_t>(bits(payload, 146, 4));
    out.quietTimeMinutes = static_cast<std::uint8_t>(bits(payload, 150, 4));
    return out;
}

std::optional<AisFlexibleBinaryMessage>
MessageParser::parseFlexibleBinaryMessage(const std::vector<std::uint8_t>& payload,
                                          std::size_t bitCount)
{
    const auto length = effectiveBitCount(payload, bitCount);
    auto header = parseAisHeader(payload);
    if (!header || (header->messageType != 25 && header->messageType != 26) || length < 40)
        return std::nullopt;

    AisFlexibleBinaryMessage out;
    out.header = *header;
    out.addressed = bits(payload, 38, 1) != 0;
    out.applicationIdentifierPresent = bits(payload, 39, 1) != 0;
    std::size_t dataStart = 40;
    if (out.addressed)
    {
        if (length < 72)
            return std::nullopt;
        out.destinationMmsi = bits(payload, 40, 30);
        dataStart = 72;
    }

    std::size_t dataEnd = length;
    if (header->messageType == 25)
    {
        if (length > 168)
            return std::nullopt;
    }
    else
    {
        if (length > 1064 || length < dataStart + 24)
            return std::nullopt;
        dataEnd = length - 24;
        if ((dataEnd - dataStart) % 8 != 0)
            return std::nullopt;
        out.itdmaCommunicationState = bits(payload, length - 20, 1) != 0;
        out.communicationState = bits(payload, length - 19, 19);
    }

    const std::size_t maximumBinaryBits =
        header->messageType == 25 ? (out.addressed ? 96 : 128) : (out.addressed ? 968 : 1000);
    if (dataEnd < dataStart || dataEnd - dataStart > maximumBinaryBits)
        return std::nullopt;
    if (out.applicationIdentifierPresent)
    {
        if (dataEnd - dataStart < 16)
            return std::nullopt;
        out.designatedAreaCode = static_cast<std::uint16_t>(bits(payload, dataStart, 10));
        out.functionIdentifier = static_cast<std::uint8_t>(bits(payload, dataStart + 10, 6));
        dataStart += 16;
    }
    out.dataBitCount = dataEnd - dataStart;
    out.data = bitSlice(payload, dataStart, out.dataBitCount);
    return out;
}

std::optional<AisSatellitePositionReport>
MessageParser::parseSatellitePositionReport(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 96)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 27)
        return std::nullopt;

    AisSatellitePositionReport out;
    out.header = *header;
    out.positionAccuracy = bits(payload, 38, 1) != 0;
    out.raim = bits(payload, 39, 1) != 0;
    out.navigationalStatus = static_cast<std::uint8_t>(bits(payload, 40, 4));
    out.longitudeDegrees = coarseCoordinate(signedBits(payload, 44, 18), 108600);
    out.latitudeDegrees = coarseCoordinate(signedBits(payload, 62, 17), 54600);
    out.speedOverGroundKnots = static_cast<std::uint8_t>(bits(payload, 79, 6));
    out.courseOverGroundDegrees = static_cast<std::uint16_t>(bits(payload, 85, 9));
    out.positionLatencyOverFiveSeconds = bits(payload, 94, 1) != 0;
    return out;
}

std::optional<AisSingleSlotAidToNavigationReport>
MessageParser::parseSingleSlotAidToNavigationReport(const std::vector<std::uint8_t>& payload)
{
    if (payload.size() * 8 < 168)
        return std::nullopt;
    auto header = parseAisHeader(payload);
    if (!header || header->messageType != 28)
        return std::nullopt;

    AisSingleSlotAidToNavigationReport out;
    out.header = *header;
    out.utcSecond = static_cast<std::uint8_t>(bits(payload, 38, 6));
    out.longitudeDegrees = coordinate(signedBits(payload, 44, 28), 108600000);
    out.latitudeDegrees = coordinate(signedBits(payload, 72, 27), 54600000);
    out.restrictedUse = static_cast<std::uint8_t>(bits(payload, 99, 2));
    out.stationType = static_cast<std::uint8_t>(bits(payload, 101, 3));
    out.aidType = static_cast<std::uint8_t>(bits(payload, 104, 7));
    out.marineResourceNumber = bits(payload, 111, 17);
    out.dimensionType = static_cast<std::uint8_t>(bits(payload, 128, 4));
    out.dimensionA = static_cast<std::uint16_t>(bits(payload, 132, 9));
    out.dimensionB = static_cast<std::uint16_t>(bits(payload, 141, 11));
    out.additionalDimensionData = bits(payload, 152, 1) != 0;
    out.charted = bits(payload, 153, 1) != 0;
    out.onStationStatus = static_cast<std::uint8_t>(bits(payload, 154, 4));
    out.status = static_cast<std::uint8_t>(bits(payload, 158, 8));
    out.authenticated = bits(payload, 167, 1) != 0;
    return out;
}

DdsFrame MessageParser::classify(const DdsFrame& input)
{
    DdsFrame out(input);
    if (out.family == "AIS")
    {
        auto h = parseAisHeader(out.payload);
        out.primitive = h ? "AIS.message." + std::to_string(h->messageType) : "AIS.invalid";
    }
    else if (out.family == "ASM")
        out.primitive = out.payload.size() * 8 >= 4
                            ? "ASM.message." + std::to_string(bits(out.payload, 0, 4))
                            : "ASM.invalid";
    else if (out.family == "VDE")
    {
        if (out.primitive != "VDE.session.data")
            out.primitive = out.payload.empty() ? "VDE.invalid"
                                                : "VDE.message." + std::to_string(out.payload[0]);
    }
    else
        out.primitive = "UNKNOWN";
    return out;
}
} // namespace JNVDES100A::VDES
