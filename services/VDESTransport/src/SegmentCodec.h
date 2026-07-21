#pragma once
#include "VDES/DdsFrame.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
class SegmentCodec
{
  public:
    explicit SegmentCodec(std::size_t maxSegmentPayload = 192);
    std::vector<DdsFrame> segment(const DdsFrame&) const;
    std::optional<DdsFrame> accept(const DdsFrame&);
    void expire(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

  private:
    struct Assembly
    {
        DdsFrame prototype;
        std::vector<std::vector<std::uint8_t>> parts;
        std::size_t received = 0;
        std::uint32_t totalLength = 0;
        std::chrono::steady_clock::time_point updated;
    };

    std::size_t _maxSegmentPayload;
    std::map<std::uint32_t, Assembly> _assemblies;
};
} // namespace JNVDES100A::VDES
