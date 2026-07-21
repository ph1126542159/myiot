#pragma once
#include <array>
#include <bitset>
#include <cstdint>

namespace JNVDES100A::VDES
{
struct VdeTerRuntimeConfiguration
{
    static constexpr std::size_t ChannelCount = 6;
    static constexpr std::size_t SlotsPerFrame = 2250;
    std::uint8_t physicalChannelNumber = 0;
    std::uint16_t frequencyChannel = 0;
    std::uint8_t bandwidth = 0;
    std::uint16_t randomAccessSelectionInterval = 0;
    std::uint8_t shortDataMessageLimit = 0;
    std::array<std::bitset<SlotsPerFrame>, ChannelCount> dataSlots;
    std::array<std::bitset<SlotsPerFrame>, ChannelCount> randomAccessSlots;
    std::array<std::bitset<SlotsPerFrame>, ChannelCount> signallingSlots;
};
} // namespace JNVDES100A::VDES
