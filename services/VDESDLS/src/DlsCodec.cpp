#include "DlsCodec.h"
#include <algorithm>

namespace JNVDES100A::VDES
{
namespace
{
using Bits = std::vector<bool>;

void appendByteLsb(Bits& bits, std::uint8_t v)
{
    for (unsigned i = 0; i < 8; ++i)
        bits.push_back((v >> i) & 1U);
}

std::vector<std::uint8_t> pack(const Bits& bits)
{
    std::vector<std::uint8_t> out((bits.size() + 7) / 8, 0);
    for (std::size_t i = 0; i < bits.size(); ++i)
        if (bits[i])
            out[i / 8] |= std::uint8_t(1U << (i % 8));
    return out;
}

Bits unpack(const std::vector<std::uint8_t>& data)
{
    Bits out;
    out.reserve(data.size() * 8);
    for (auto v : data)
        appendByteLsb(out, v);
    return out;
}

const Bits kFlag = {false, true, true, true, true, true, true, false};
} // namespace

std::uint16_t DlsCodec::crc16X25(const std::vector<std::uint8_t>& data)
{
    std::uint16_t crc = 0xffff;
    for (auto byte : data)
    {
        crc ^= byte;
        for (int i = 0; i < 8; ++i)
            crc = (crc & 1U) ? std::uint16_t((crc >> 1) ^ 0x8408U) : std::uint16_t(crc >> 1);
    }
    return crc ^ 0xffffU;
}

std::uint32_t DlsCodec::crc32IsoHdlc(const std::vector<std::uint8_t>& data)
{
    std::uint32_t crc = 0xffffffffU;
    for (auto byte : data)
    {
        crc ^= byte;
        for (int i = 0; i < 8; ++i)
            crc = (crc & 1U) ? (crc >> 1) ^ 0xedb88320U : crc >> 1;
    }
    return crc ^ 0xffffffffU;
}

std::vector<std::uint8_t> DlsCodec::encodeAis(const std::vector<std::uint8_t>& payload)
{
    auto body = payload;
    const auto fcs = crc16X25(payload);
    body.push_back(fcs & 0xff);
    body.push_back(fcs >> 8);
    Bits bits(kFlag);
    unsigned ones = 0;
    for (auto byte : body)
        for (unsigned i = 0; i < 8; ++i)
        {
            const bool bit = (byte >> i) & 1U;
            bits.push_back(bit);
            if (bit)
            {
                if (++ones == 5)
                {
                    bits.push_back(false);
                    ones = 0;
                }
            }
            else
                ones = 0;
        }
    bits.insert(bits.end(), kFlag.begin(), kFlag.end());
    return pack(bits);
}

std::optional<std::vector<std::uint8_t>> DlsCodec::decodeAis(const std::vector<std::uint8_t>& frame)
{
    const auto bits = unpack(frame);
    auto first = std::search(bits.begin(), bits.end(), kFlag.begin(), kFlag.end());
    if (first == bits.end())
        return std::nullopt;
    first += kFlag.size();
    auto last = std::search(first, bits.end(), kFlag.begin(), kFlag.end());
    if (last == bits.end())
        return std::nullopt;
    Bits bodyBits;
    unsigned ones = 0;
    for (auto it = first; it != last; ++it)
    {
        const bool bit = *it;
        if (bit)
        {
            bodyBits.push_back(true);
            if (++ones == 5)
            {
                ++it;
                if (it == last || *it)
                    return std::nullopt;
                ones = 0;
            }
        }
        else
        {
            bodyBits.push_back(false);
            ones = 0;
        }
    }
    if (bodyBits.size() % 8 != 0)
        return std::nullopt;
    auto body = pack(bodyBits);
    if (body.size() < 2)
        return std::nullopt;
    const std::uint16_t expected =
        std::uint16_t(body[body.size() - 2]) | (std::uint16_t(body.back()) << 8);
    body.resize(body.size() - 2);
    if (crc16X25(body) != expected)
        return std::nullopt;
    return body;
}

std::vector<std::uint8_t> DlsCodec::encodeVdes(const std::vector<std::uint8_t>& payload)
{
    auto out = payload;
    const auto crc = crc32IsoHdlc(payload);
    out.push_back(crc >> 24);
    out.push_back(crc >> 16);
    out.push_back(crc >> 8);
    out.push_back(crc);
    return out;
}

std::optional<std::vector<std::uint8_t>>
DlsCodec::decodeVdes(const std::vector<std::uint8_t>& frame)
{
    if (frame.size() < 4)
        return std::nullopt;
    std::vector<std::uint8_t> payload(frame.begin(), frame.end() - 4);
    const auto p = frame.size() - 4;
    const std::uint32_t expected = (std::uint32_t(frame[p]) << 24) |
                                   (std::uint32_t(frame[p + 1]) << 16) |
                                   (std::uint32_t(frame[p + 2]) << 8) | frame[p + 3];
    if (crc32IsoHdlc(payload) != expected)
        return std::nullopt;
    return payload;
}
} // namespace JNVDES100A::VDES
