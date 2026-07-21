#pragma once
#include "VDES/VdeTerRuntimeConfiguration.h"
#include <array>
#include <bitset>
#include <cstdint>
#include <vector>

namespace JNVDES100A::VDES
{
enum class SlotOwner : std::uint8_t
{
    Free = 0,
    Received = 1,
    CommunicationState = 2,
    Fatdma = 3,
    OwnReservation = 4
};

struct SlotState
{
    SlotOwner owner = SlotOwner::Free;
    std::uint8_t timeout = 0;
};

class SlotTable
{
  public:
    static constexpr std::uint16_t SlotsPerFrame = 2250;
    static constexpr std::uint8_t ChannelCount = 6;
    SlotState get(std::uint8_t, std::uint16_t) const;
    bool reserve(std::uint8_t, std::uint16_t, std::uint8_t, SlotOwner, std::uint8_t);
    void release(std::uint8_t, std::uint16_t, std::uint8_t);
    void advanceFrame();
    std::vector<std::uint16_t> candidates(std::uint8_t, std::uint16_t, std::uint16_t,
                                          std::uint8_t) const;
    void applyVdeConfiguration(const VdeTerRuntimeConfiguration&);

  private:
    using Channel = std::array<SlotState, SlotsPerFrame>;
    std::array<Channel, ChannelCount> _channels{};
    std::array<std::bitset<SlotsPerFrame>, ChannelCount> _vdeDataSlots{};
    bool _vdeConfigured = false;
};
} // namespace JNVDES100A::VDES
