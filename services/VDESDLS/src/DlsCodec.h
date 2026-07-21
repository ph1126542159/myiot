#pragma once
#include <cstdint>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
class DlsCodec
{
  public:
    static std::uint16_t crc16X25(const std::vector<std::uint8_t>&);
    static std::uint32_t crc32IsoHdlc(const std::vector<std::uint8_t>&);
    static std::vector<std::uint8_t> encodeAis(const std::vector<std::uint8_t>&);
    static std::optional<std::vector<std::uint8_t>> decodeAis(const std::vector<std::uint8_t>&);
    static std::vector<std::uint8_t> encodeVdes(const std::vector<std::uint8_t>&);
    static std::optional<std::vector<std::uint8_t>> decodeVdes(const std::vector<std::uint8_t>&);
};
} // namespace JNVDES100A::VDES
