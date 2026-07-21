#include "VdeTerBulletinCodec.h"
#include <cmath>
#include <limits>

namespace JNVDES100A::VDES
{
namespace
{
class BitWriter
{
  public:
    void put(std::uint32_t value, std::size_t count)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto bit = count - 1 - i;
            if (_bits % 8 == 0)
                _data.push_back(0);
            if ((value >> bit) & 1U)
                _data.back() |= std::uint8_t(1U << (7 - _bits % 8));
            ++_bits;
        }
    }

    void bytes(const std::uint8_t* begin, std::size_t count)
    {
        for (std::size_t i = 0; i < count; ++i)
            put(begin[i], 8);
    }

    bool byteAligned() const
    {
        return _bits % 8 == 0;
    }

    std::vector<std::uint8_t> take()
    {
        return std::move(_data);
    }

  private:
    std::vector<std::uint8_t> _data;
    std::size_t _bits = 0;
};

class BitReader
{
  public:
    explicit BitReader(const std::vector<std::uint8_t>& data) : _data(data) {}

    std::optional<std::uint32_t> get(std::size_t count)
    {
        if (count > 32 || count > remaining())
            return std::nullopt;
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < count; ++i, ++_position)
            value = (value << 1) | ((_data[_position / 8] >> (7 - _position % 8)) & 1U);
        return value;
    }

    std::size_t remaining() const
    {
        return _data.size() * 8 - _position;
    }

    bool byteAligned() const
    {
        return _position % 8 == 0;
    }

  private:
    const std::vector<std::uint8_t>& _data;
    std::size_t _position = 0;
};

std::optional<std::int32_t> coordinate(double degrees, unsigned bits, double limit)
{
    if (!std::isfinite(degrees) || degrees < -limit || degrees > limit)
        return std::nullopt;
    const auto value = std::llround(degrees * 600.0);
    const auto minimum = -(std::int64_t(1) << (bits - 1));
    const auto maximum = (std::int64_t(1) << (bits - 1)) - 1;
    if (value < minimum || value > maximum)
        return std::nullopt;
    return static_cast<std::int32_t>(value);
}

std::int32_t signedValue(std::uint32_t value, unsigned bits)
{
    const auto sign = std::uint32_t(1) << (bits - 1);
    return static_cast<std::int32_t>((value ^ sign) - sign);
}

bool validFrameSize(std::uint8_t size)
{
    return size == 3 || size == 5 || size == 15;
}
} // namespace

std::optional<std::vector<std::uint8_t>>
VdeTerBulletinCodec::encode(const VdeTerBulletinPayload& bulletin)
{
    if (!validFrameSize(bulletin.tdmaFrameSizeHexslots) || bulletin.physicalChannels.size() > 255 ||
        bulletin.modulationCodingProtocolVersion != 0 || bulletin.serviceArea.priority > 3)
        return std::nullopt;
    const auto neLon = coordinate(bulletin.serviceArea.northEastLongitudeDegrees, 18, 180);
    const auto neLat = coordinate(bulletin.serviceArea.northEastLatitudeDegrees, 17, 90);
    const auto swLon = coordinate(bulletin.serviceArea.southWestLongitudeDegrees, 18, 180);
    const auto swLat = coordinate(bulletin.serviceArea.southWestLatitudeDegrees, 17, 90);
    if (!neLon || !neLat || !swLon || !swLat)
        return std::nullopt;

    BitWriter writer;
    writer.put(bulletin.startTimeSecondsSince2000, 32);
    writer.put(bulletin.validityMinutes, 16);
    writer.put(bulletin.tdmaFrameSizeHexslots, 8);
    writer.put(static_cast<std::uint8_t>(bulletin.physicalChannels.size()), 8);
    for (const auto& channel : bulletin.physicalChannels)
    {
        std::size_t logicalCount = 0;
        for (const auto& tdma : channel.tdmaChannels)
            logicalCount += tdma.size();
        if (channel.frequencyChannel > 4095 || channel.bandwidth > 2 ||
            channel.randomAccessSelectionInterval > 511 || channel.shortDataMessageLimit > 127 ||
            logicalCount > 6 * 63)
            return std::nullopt;
        writer.put(channel.number, 8);
        writer.put(channel.frequencyChannel, 12);
        writer.put(0, 1);
        writer.put(channel.bandwidth, 2);
        writer.put(channel.mobileTransmit, 1);
        writer.put(channel.randomAccessSelectionInterval, 9);
        writer.put(channel.shortDataMessageLimit, 7);
        for (const auto& tdma : channel.tdmaChannels)
        {
            if (tdma.size() > 63)
                return std::nullopt;
            writer.put(static_cast<std::uint8_t>(tdma.size()), 6);
        }
        for (const auto& tdma : channel.tdmaChannels)
            for (const auto& logical : tdma)
            {
                if (logical.function > 5)
                    return std::nullopt;
                writer.put(logical.function, 3);
                writer.put(logical.repeat, 1);
                writer.put(logical.durationSlots, 8);
            }
        if (logicalCount % 2 == 0)
            writer.put(0, 4);
    }
    if (!writer.byteAligned())
        return std::nullopt;
    writer.put(bulletin.modulationCodingProtocolVersion, 8);
    writer.put(static_cast<std::uint32_t>(*neLon) & 0x3ffffU, 18);
    writer.put(static_cast<std::uint32_t>(*neLat) & 0x1ffffU, 17);
    writer.put(static_cast<std::uint32_t>(*swLon) & 0x3ffffU, 18);
    writer.put(static_cast<std::uint32_t>(*swLat) & 0x1ffffU, 17);
    writer.put(bulletin.serviceArea.priority, 2);
    writer.bytes(bulletin.certificateFingerprint.data(), bulletin.certificateFingerprint.size());
    writer.bytes(bulletin.authenticationSequence.data(), bulletin.authenticationSequence.size());
    return writer.take();
}

std::optional<VdeTerBulletinPayload>
VdeTerBulletinCodec::decode(const std::vector<std::uint8_t>& encoded)
{
    constexpr std::size_t minimumBytes = 7 + 1 + 9 + 6 + 64;
    if (encoded.size() < minimumBytes)
        return std::nullopt;
    BitReader reader(encoded);
    VdeTerBulletinPayload out;
    auto start = reader.get(32);
    auto validity = reader.get(16);
    auto frameSize = reader.get(8);
    auto physicalCount = reader.get(8);
    if (!start || !validity || !frameSize || !physicalCount ||
        !validFrameSize(static_cast<std::uint8_t>(*frameSize)))
        return std::nullopt;
    out.startTimeSecondsSince2000 = *start;
    out.validityMinutes = static_cast<std::uint16_t>(*validity);
    out.tdmaFrameSizeHexslots = static_cast<std::uint8_t>(*frameSize);
    out.physicalChannels.reserve(*physicalCount);
    for (std::size_t p = 0; p < *physicalCount; ++p)
    {
        VdeTerPhysicalChannel channel;
        auto number = reader.get(8);
        auto frequency = reader.get(12);
        auto reserved = reader.get(1);
        auto bandwidth = reader.get(2);
        auto transmit = reader.get(1);
        auto interval = reader.get(9);
        auto limit = reader.get(7);
        if (!number || !frequency || !reserved || *reserved != 0 || !bandwidth || *bandwidth > 2 ||
            !transmit || !interval || !limit)
            return std::nullopt;
        channel.number = static_cast<std::uint8_t>(*number);
        channel.frequencyChannel = static_cast<std::uint16_t>(*frequency);
        channel.bandwidth = static_cast<std::uint8_t>(*bandwidth);
        channel.mobileTransmit = *transmit != 0;
        channel.randomAccessSelectionInterval = static_cast<std::uint16_t>(*interval);
        channel.shortDataMessageLimit = static_cast<std::uint8_t>(*limit);
        std::array<std::uint8_t, 6> counts{};
        std::size_t logicalCount = 0;
        for (auto& count : counts)
        {
            auto value = reader.get(6);
            if (!value)
                return std::nullopt;
            count = static_cast<std::uint8_t>(*value);
            logicalCount += count;
        }
        for (std::size_t tdma = 0; tdma < counts.size(); ++tdma)
            for (std::size_t i = 0; i < counts[tdma]; ++i)
            {
                auto function = reader.get(3);
                auto repeat = reader.get(1);
                auto duration = reader.get(8);
                if (!function || *function > 5 || !repeat || !duration)
                    return std::nullopt;
                channel.tdmaChannels[tdma].push_back({static_cast<std::uint8_t>(*function),
                                                      *repeat != 0,
                                                      static_cast<std::uint8_t>(*duration)});
            }
        if (logicalCount % 2 == 0)
        {
            auto padding = reader.get(4);
            if (!padding || *padding != 0)
                return std::nullopt;
        }
        out.physicalChannels.push_back(std::move(channel));
    }
    if (!reader.byteAligned() || reader.remaining() != (1 + 9 + 6 + 64) * 8)
        return std::nullopt;
    auto version = reader.get(8);
    auto neLon = reader.get(18);
    auto neLat = reader.get(17);
    auto swLon = reader.get(18);
    auto swLat = reader.get(17);
    auto priority = reader.get(2);
    if (!version || *version != 0 || !neLon || !neLat || !swLon || !swLat || !priority)
        return std::nullopt;
    out.modulationCodingProtocolVersion = static_cast<std::uint8_t>(*version);
    out.serviceArea.northEastLongitudeDegrees = signedValue(*neLon, 18) / 600.0;
    out.serviceArea.northEastLatitudeDegrees = signedValue(*neLat, 17) / 600.0;
    out.serviceArea.southWestLongitudeDegrees = signedValue(*swLon, 18) / 600.0;
    out.serviceArea.southWestLatitudeDegrees = signedValue(*swLat, 17) / 600.0;
    out.serviceArea.priority = static_cast<std::uint8_t>(*priority);
    for (auto& byte : out.certificateFingerprint)
    {
        auto value = reader.get(8);
        if (!value)
            return std::nullopt;
        byte = static_cast<std::uint8_t>(*value);
    }
    for (auto& byte : out.authenticationSequence)
    {
        auto value = reader.get(8);
        if (!value)
            return std::nullopt;
        byte = static_cast<std::uint8_t>(*value);
    }
    return reader.remaining() == 0 ? std::optional<VdeTerBulletinPayload>(out) : std::nullopt;
}

std::optional<VdeTerRuntimeConfiguration>
VdeTerBulletinCodec::authenticatedRuntimeConfiguration(const std::vector<std::uint8_t>& encoded,
                                                       const Authenticator& authenticator)
{
    auto bulletin = decode(encoded);
    if (!bulletin || encoded.size() < bulletin->authenticationSequence.size())
        return std::nullopt;
    const std::vector<std::uint8_t> authenticatedBytes(
        encoded.begin(), encoded.end() - bulletin->authenticationSequence.size());
    if (!authenticator.verify(authenticatedBytes, bulletin->certificateFingerprint,
                              bulletin->authenticationSequence))
        return std::nullopt;
    const VdeTerPhysicalChannel* selected = nullptr;
    for (const auto& physical : bulletin->physicalChannels)
        if (physical.mobileTransmit)
        {
            selected = &physical;
            break;
        }
    if (!selected)
        return std::nullopt;

    VdeTerRuntimeConfiguration runtime;
    runtime.physicalChannelNumber = selected->number;
    runtime.frequencyChannel = selected->frequencyChannel;
    runtime.bandwidth = selected->bandwidth;
    runtime.randomAccessSelectionInterval = selected->randomAccessSelectionInterval;
    runtime.shortDataMessageLimit = selected->shortDataMessageLimit;
    for (std::size_t channel = 0; channel < selected->tdmaChannels.size(); ++channel)
    {
        const auto& definitions = selected->tdmaChannels[channel];
        std::size_t duration = 0;
        for (const auto& logical : definitions)
            duration += logical.durationSlots;
        if (duration != bulletin->tdmaFrameSizeHexslots)
            return std::nullopt;
        for (std::size_t frame = 0; frame < VdeTerRuntimeConfiguration::SlotsPerFrame;
             frame += bulletin->tdmaFrameSizeHexslots)
        {
            std::size_t offset = 0;
            for (const auto& logical : definitions)
            {
                for (std::size_t i = 0; i < logical.durationSlots; ++i)
                {
                    const auto slot = frame + offset + i;
                    if (slot >= VdeTerRuntimeConfiguration::SlotsPerFrame)
                        break;
                    if (logical.function == 3)
                        runtime.dataSlots[channel].set(slot);
                    else if (logical.function == 1)
                        runtime.randomAccessSlots[channel].set(slot);
                    else if (logical.function == 2 || logical.function == 4)
                        runtime.signallingSlots[channel].set(slot);
                }
                offset += logical.durationSlots;
            }
        }
    }
    return runtime;
}
} // namespace JNVDES100A::VDES
