#pragma once
#include "VdeTerMessageCodec.h"
#include <chrono>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

namespace JNVDES100A::VDES
{
class VdeTerBulletinAssembler
{
  public:
    std::optional<std::vector<std::uint8_t>> accept(const VdeTerMessage&);
    void expire(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

  private:
    using Key = std::tuple<std::uint32_t, std::uint8_t, std::uint16_t>;

    struct Assembly
    {
        std::uint8_t expectedFragments = 0;
        std::uint8_t nextFragment = 2;
        std::vector<std::uint8_t> payload;
        std::chrono::steady_clock::time_point updated;
    };

    std::map<Key, Assembly> _assemblies;
};
} // namespace JNVDES100A::VDES
