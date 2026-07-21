#pragma once
#include "VDES/DdsFrame.h"
#include "VDES/VdeTerRuntimeConfiguration.h"
#include <array>
#include <bitset>
#include <optional>

namespace JNVDES100A::VDES
{
class NetworkScheduler
{
  public:
    static constexpr std::uint16_t SlotsPerFrame = 2250;
    std::optional<DdsFrame> schedule(const DdsFrame&);
    void release(std::uint8_t, std::uint16_t, std::uint8_t);
    double utilization(std::uint8_t) const;
    void applyVdeConfiguration(const VdeTerRuntimeConfiguration&);

  private:
    bool free(std::uint8_t, std::uint16_t, std::uint8_t) const;
    std::array<std::bitset<SlotsPerFrame>, 6> _used{};
    std::array<std::bitset<SlotsPerFrame>, 6> _vdeDataSlots{};
    bool _vdeConfigured = false;
};
} // namespace JNVDES100A::VDES
