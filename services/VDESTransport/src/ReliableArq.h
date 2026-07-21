#pragma once

#include "VDES/DdsFrame.h"

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
enum class ArqResult
{
    Unknown,
    Pending,
    Delivered,
    Failed
};

class ReliableArq
{
  public:
    explicit ReliableArq(std::chrono::milliseconds timeout = std::chrono::milliseconds(1500),
                         unsigned maxRetries = 3);

    void track(const std::vector<DdsFrame>& segments,
               std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    bool acknowledge(std::uint32_t messageId, std::uint16_t segmentIndex);
    std::optional<DdsFrame>
    reject(std::uint32_t messageId, std::uint16_t segmentIndex,
           std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    std::vector<DdsFrame>
    poll(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    ArqResult status(std::uint32_t messageId) const;

    static DdsFrame makeControl(const DdsFrame& segment, bool acknowledged);
    static bool parseControl(const DdsFrame&, std::uint32_t& messageId, std::uint16_t& segmentIndex,
                             bool& acknowledged);
    static bool parseSegment(const DdsFrame&, std::uint32_t& messageId,
                             std::uint16_t& segmentIndex);

  private:
    struct Pending
    {
        DdsFrame frame;
        std::chrono::steady_clock::time_point deadline;
        unsigned retries = 0;
        bool acknowledged = false;
    };

    struct Session
    {
        std::map<std::uint16_t, Pending> segments;
        ArqResult result = ArqResult::Pending;
    };

    std::chrono::milliseconds _timeout;
    unsigned _maxRetries;
    std::map<std::uint32_t, Session> _sessions;
};
} // namespace JNVDES100A::VDES
