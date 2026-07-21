#include "AsmMessageParser.h"
#include <algorithm>

namespace JNVDES100A::VDES
{
namespace
{
std::uint32_t bits(const std::vector<std::uint8_t>& data, std::size_t start, std::size_t count)
{
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto position = start + i;
        value = (value << 1) | ((data[position / 8] >> (7 - position % 8)) & 1U);
    }
    return value;
}

std::int32_t signedBits(const std::vector<std::uint8_t>& data, std::size_t start, std::size_t count)
{
    const auto raw = bits(data, start, count);
    const auto sign = std::uint32_t(1) << (count - 1);
    return static_cast<std::int32_t>((raw ^ sign) - sign);
}

std::vector<std::uint8_t> bitSlice(const std::vector<std::uint8_t>& data, std::size_t start,
                                   std::size_t count)
{
    std::vector<std::uint8_t> out((count + 7) / 8, 0);
    for (std::size_t i = 0; i < count; ++i)
        if ((data[(start + i) / 8] >> (7 - ((start + i) % 8))) & 1U)
            out[i / 8] |= std::uint8_t(1U << (7 - i % 8));
    return out;
}

std::size_t effectiveLength(const std::vector<std::uint8_t>& data, std::size_t bitCount)
{
    return bitCount == 0 ? data.size() * 8 : std::min(bitCount, data.size() * 8);
}

std::optional<double> coarseCoordinate(std::int32_t raw, std::int32_t unavailable)
{
    if (raw == unavailable)
        return std::nullopt;
    return static_cast<double>(raw) / 600.0;
}

AsmMitdmaState parseMitdma(const std::vector<std::uint8_t>& payload, std::size_t start)
{
    AsmMitdmaState out;
    out.transmitBlockCounter = static_cast<std::uint8_t>(bits(payload, start, 4));
    out.blockIdentifier = static_cast<std::uint8_t>(bits(payload, start + 4, 4));
    out.slotIncrement[0] = static_cast<std::uint8_t>(bits(payload, start + 8, 8));
    out.slotCount[0] = static_cast<std::uint8_t>(bits(payload, start + 16, 2));
    out.slotIncrement[1] = static_cast<std::uint8_t>(bits(payload, start + 18, 8));
    out.slotCount[1] = static_cast<std::uint8_t>(bits(payload, start + 26, 2));
    out.slotIncrement[2] = static_cast<std::uint8_t>(bits(payload, start + 28, 8));
    out.slotCount[2] = static_cast<std::uint8_t>(bits(payload, start + 36, 2));
    return out;
}

std::optional<std::uint16_t> incrementSlots(std::uint8_t code)
{
    static constexpr std::array<std::uint16_t, 14> values = {0,   30,  45,  50,  75,  90,  125,
                                                             150, 225, 250, 375, 450, 750, 1125};
    if (code >= values.size())
        return std::nullopt;
    return values[code];
}
} // namespace

std::optional<AsmHeader> AsmMessageParser::parseHeader(const std::vector<std::uint8_t>& payload,
                                                       std::size_t bitCount)
{
    if (effectiveLength(payload, bitCount) < 45)
        return std::nullopt;
    return AsmHeader{static_cast<std::uint8_t>(bits(payload, 0, 4)), bits(payload, 4, 1) != 0,
                     static_cast<std::uint8_t>(bits(payload, 5, 2)),
                     static_cast<std::uint8_t>(bits(payload, 7, 6)), bits(payload, 13, 32)};
}

std::optional<AsmDataMessage>
AsmMessageParser::parseDataMessage(const std::vector<std::uint8_t>& payload, std::size_t bitCount)
{
    const auto length = effectiveLength(payload, bitCount);
    auto header = parseHeader(payload, length);
    if (!header || header->messageId > 6 || header->messageId == 5)
        return std::nullopt;

    AsmDataMessage out;
    out.header = *header;
    std::size_t countStart = 45;
    std::size_t dataStart = 56;
    if (header->messageId == 3 || header->messageId == 4)
    {
        if (length < 88)
            return std::nullopt;
        out.destinationId = bits(payload, 45, 32);
        countStart = 77;
        dataStart = 88;
    }
    else if (header->messageId == 6)
    {
        if (length < 128)
            return std::nullopt;
        AisGeographicArea area;
        area.northEastLongitudeDegrees = coarseCoordinate(signedBits(payload, 45, 18), 108600);
        area.northEastLatitudeDegrees = coarseCoordinate(signedBits(payload, 63, 17), 54600);
        area.southWestLongitudeDegrees = coarseCoordinate(signedBits(payload, 80, 18), 108600);
        area.southWestLatitudeDegrees = coarseCoordinate(signedBits(payload, 98, 17), 54600);
        out.geographicArea = area;
        countStart = 115;
        dataStart = 128;
    }

    const auto dataCount = static_cast<std::size_t>(bits(payload, countStart, 11));
    const bool scheduled = header->messageId == 1 || header->messageId == 3;
    const auto footerBits = scheduled ? std::size_t(40) : 0;
    if (dataCount == 0 || length < dataStart + footerBits ||
        dataCount > length - dataStart - footerBits)
        return std::nullopt;
    if (header->messageId != 0)
    {
        if (dataCount < 16)
            return std::nullopt;
        out.designatedAreaCode = static_cast<std::uint16_t>(bits(payload, dataStart, 10));
        out.functionIdentifier = static_cast<std::uint8_t>(bits(payload, dataStart + 10, 6));
        dataStart += 16;
        out.applicationBitCount = dataCount - 16;
    }
    else
        out.applicationBitCount = dataCount;
    out.applicationData = bitSlice(payload, dataStart, out.applicationBitCount);
    if (scheduled)
        out.mitdma = parseMitdma(payload, length - 40);
    return out;
}

std::optional<AsmAcknowledgement>
AsmMessageParser::parseAcknowledgement(const std::vector<std::uint8_t>& payload,
                                       std::size_t bitCount)
{
    const auto length = effectiveLength(payload, bitCount);
    auto header = parseHeader(payload, length);
    if (!header || header->messageId != 5 || length < 103)
        return std::nullopt;
    return AsmAcknowledgement{*header, bits(payload, 45, 32),
                              static_cast<std::uint16_t>(bits(payload, 77, 16)),
                              static_cast<std::uint8_t>(bits(payload, 93, 2)),
                              static_cast<std::uint8_t>(bits(payload, 95, 8))};
}

std::optional<AsmDataLinkManagement>
AsmMessageParser::parseDataLinkManagement(const std::vector<std::uint8_t>& payload,
                                          std::size_t bitCount)
{
    const auto length = effectiveLength(payload, bitCount);
    auto header = parseHeader(payload, length);
    if (!header || header->messageId != 7 || length < 256)
        return std::nullopt;

    AsmDataLinkManagement out;
    out.header = *header;
    for (std::size_t i = 0; i < out.reservations.size(); ++i)
    {
        const auto start = 45 + i * 26;
        const auto channel = static_cast<std::uint8_t>(bits(payload, start, 2));
        if (channel == 3)
            continue;

        AsmReservationBlock reservation;
        reservation.channelSelection = channel;
        reservation.offset = static_cast<std::uint16_t>(bits(payload, start + 2, 12));
        reservation.slotCount = static_cast<std::uint8_t>(bits(payload, start + 14, 4));
        reservation.timeoutMinutes = static_cast<std::uint8_t>(bits(payload, start + 18, 4));
        reservation.incrementCode = static_cast<std::uint8_t>(bits(payload, start + 22, 4));
        const auto increment = incrementSlots(reservation.incrementCode);
        if (reservation.slotCount == 0 || !increment)
            return std::nullopt;
        reservation.incrementSlots = *increment;
        out.reservations[i] = reservation;
    }
    return out;
}
} // namespace JNVDES100A::VDES
