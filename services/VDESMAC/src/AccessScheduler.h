#pragma once
#include "VDES/DdsFrame.h"
#include "VDES/VdeTerRuntimeConfiguration.h"
#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <string>

namespace JNVDES100A::VDES
{
class AccessScheduler
{
  public:
    static constexpr std::uint16_t SlotsPerFrame = 2250;
    void observe(std::uint8_t channel, std::uint16_t slot, std::uint8_t count,
                 std::uint8_t timeout = 1);
    void advanceFrame();
    std::optional<std::uint16_t> select(const DdsFrame& request);
    void applyVdeConfiguration(const VdeTerRuntimeConfiguration&);

  private:
    bool free(std::uint8_t, std::uint16_t, std::uint8_t) const;
    void occupy(std::uint8_t, std::uint16_t, std::uint8_t, std::uint8_t);
    using Channel = std::array<std::uint8_t, SlotsPerFrame>;
    std::array<Channel, 6> _timeout{};
    std::array<std::bitset<SlotsPerFrame>, 6> _vdeDataSlots{};
    std::array<std::bitset<SlotsPerFrame>, 6> _vdeRandomAccessSlots{};
    bool _vdeConfigured = false;
};
} // namespace JNVDES100A::VDES
