#include "SegmentCodec.h"
#include <algorithm>
#include <stdexcept>

namespace JNVDES100A::VDES
{
namespace
{
constexpr std::size_t kHeaderSize = 16;

void put16(std::vector<std::uint8_t>& b, std::uint16_t v)
{
    b.push_back(v >> 8);
    b.push_back(v);
}

void put32(std::vector<std::uint8_t>& b, std::uint32_t v)
{
    b.push_back(v >> 24);
    b.push_back(v >> 16);
    b.push_back(v >> 8);
    b.push_back(v);
}

std::uint16_t get16(const std::vector<std::uint8_t>& b, std::size_t p)
{
    return (std::uint16_t(b[p]) << 8) | b[p + 1];
}

std::uint32_t get32(const std::vector<std::uint8_t>& b, std::size_t p)
{
    return (std::uint32_t(b[p]) << 24) | (std::uint32_t(b[p + 1]) << 16) |
           (std::uint32_t(b[p + 2]) << 8) | b[p + 3];
}
} // namespace

SegmentCodec::SegmentCodec(std::size_t maxPayload) : _maxSegmentPayload(maxPayload)
{
    if (maxPayload == 0 || maxPayload > 65535)
        throw std::invalid_argument("invalid transport segment size");
}

std::vector<DdsFrame> SegmentCodec::segment(const DdsFrame& input) const
{
    const std::size_t count = std::max<std::size_t>(
        1, (input.payload.size() + _maxSegmentPayload - 1) / _maxSegmentPayload);
    if (count > 65535 || input.payload.size() > 0xffffffffULL)
        throw std::length_error("transport SDU is too large");
    std::vector<DdsFrame> out;
    out.reserve(count);
    const auto messageId = static_cast<std::uint32_t>(input.sequence);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto begin = std::min(input.payload.size(), i * _maxSegmentPayload);
        const auto end = std::min(input.payload.size(), begin + _maxSegmentPayload);
        DdsFrame frame(input);
        frame.payload.clear();
        frame.payload.reserve(kHeaderSize + end - begin);
        frame.payload.insert(frame.payload.end(),
                             {'V', 'T', 1, static_cast<std::uint8_t>(i + 1 == count ? 1 : 0)});
        put32(frame.payload, messageId);
        put16(frame.payload, static_cast<std::uint16_t>(i));
        put16(frame.payload, static_cast<std::uint16_t>(count));
        put32(frame.payload, static_cast<std::uint32_t>(input.payload.size()));
        frame.payload.insert(frame.payload.end(), input.payload.begin() + begin,
                             input.payload.begin() + end);
        frame.primitive += ".segment";
        out.push_back(std::move(frame));
    }
    return out;
}

std::optional<DdsFrame> SegmentCodec::accept(const DdsFrame& input)
{
    if (input.payload.size() < kHeaderSize || input.payload[0] != 'V' || input.payload[1] != 'T' ||
        input.payload[2] != 1)
        return input;
    const auto id = get32(input.payload, 4);
    const auto index = get16(input.payload, 8);
    const auto count = get16(input.payload, 10);
    const auto total = get32(input.payload, 12);
    if (count == 0 || index >= count || total > 16U * 1024U * 1024U)
        return std::nullopt;
    auto& a = _assemblies[id];
    if (a.parts.empty())
    {
        a.prototype = input;
        a.parts.resize(count);
        a.totalLength = total;
    }
    if (a.parts.size() != count || a.totalLength != total)
    {
        _assemblies.erase(id);
        return std::nullopt;
    }
    if (a.parts[index].empty())
    {
        a.parts[index].assign(input.payload.begin() + kHeaderSize, input.payload.end());
        ++a.received;
    }
    a.updated = std::chrono::steady_clock::now();
    if (a.received != count)
        return std::nullopt;
    DdsFrame result(a.prototype);
    result.payload.clear();
    result.payload.reserve(total);
    for (const auto& part : a.parts)
        result.payload.insert(result.payload.end(), part.begin(), part.end());
    if (result.payload.size() != total)
    {
        _assemblies.erase(id);
        return std::nullopt;
    }
    const std::string suffix = ".segment";
    if (result.primitive.size() >= suffix.size() &&
        result.primitive.compare(result.primitive.size() - suffix.size(), suffix.size(), suffix) ==
            0)
        result.primitive.resize(result.primitive.size() - suffix.size());
    _assemblies.erase(id);
    return result;
}

void SegmentCodec::expire(std::chrono::steady_clock::time_point now)
{
    for (auto it = _assemblies.begin(); it != _assemblies.end();)
        if (now - it->second.updated > std::chrono::seconds(30))
            it = _assemblies.erase(it);
        else
            ++it;
}
} // namespace JNVDES100A::VDES
