#include "ReliableArq.h"

#include <stdexcept>

namespace JNVDES100A::VDES
{
namespace
{
std::uint16_t get16(const std::vector<std::uint8_t>& b, std::size_t p)
{
    return (std::uint16_t(b[p]) << 8) | b[p + 1];
}

std::uint32_t get32(const std::vector<std::uint8_t>& b, std::size_t p)
{
    return (std::uint32_t(b[p]) << 24) | (std::uint32_t(b[p + 1]) << 16) |
           (std::uint32_t(b[p + 2]) << 8) | b[p + 3];
}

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
} // namespace

ReliableArq::ReliableArq(std::chrono::milliseconds timeout, unsigned maxRetries)
    : _timeout(timeout), _maxRetries(maxRetries)
{
    if (timeout.count() <= 0 || maxRetries == 0)
        throw std::invalid_argument("invalid ARQ policy");
}

bool ReliableArq::parseSegment(const DdsFrame& frame, std::uint32_t& id, std::uint16_t& index)
{
    if (frame.payload.size() < 16 || frame.payload[0] != 'V' || frame.payload[1] != 'T' ||
        frame.payload[2] != 1)
        return false;
    id = get32(frame.payload, 4);
    index = get16(frame.payload, 8);
    return true;
}

void ReliableArq::track(const std::vector<DdsFrame>& frames,
                        std::chrono::steady_clock::time_point now)
{
    for (const auto& frame : frames)
    {
        std::uint32_t id = 0;
        std::uint16_t index = 0;
        if (!parseSegment(frame, id, index))
            continue;
        auto& session = _sessions[id];
        session.result = ArqResult::Pending;
        session.segments[index] = {frame, now + _timeout, 0, false};
    }
}

bool ReliableArq::acknowledge(std::uint32_t id, std::uint16_t index)
{
    auto session = _sessions.find(id);
    if (session == _sessions.end())
        return false;
    auto segment = session->second.segments.find(index);
    if (segment == session->second.segments.end())
        return false;
    segment->second.acknowledged = true;
    bool complete = true;
    for (const auto& item : session->second.segments)
        complete = complete && item.second.acknowledged;
    if (complete)
        session->second.result = ArqResult::Delivered;
    return true;
}

std::optional<DdsFrame> ReliableArq::reject(std::uint32_t id, std::uint16_t index,
                                            std::chrono::steady_clock::time_point now)
{
    auto session = _sessions.find(id);
    if (session == _sessions.end())
        return std::nullopt;
    auto segment = session->second.segments.find(index);
    if (segment == session->second.segments.end() || segment->second.acknowledged)
        return std::nullopt;
    if (segment->second.retries >= _maxRetries)
    {
        session->second.result = ArqResult::Failed;
        return std::nullopt;
    }
    ++segment->second.retries;
    segment->second.deadline = now + _timeout;
    return segment->second.frame;
}

std::vector<DdsFrame> ReliableArq::poll(std::chrono::steady_clock::time_point now)
{
    std::vector<DdsFrame> due;
    for (auto& session : _sessions)
    {
        if (session.second.result != ArqResult::Pending)
            continue;
        for (auto& segment : session.second.segments)
        {
            auto& pending = segment.second;
            if (pending.acknowledged || now < pending.deadline)
                continue;
            if (pending.retries >= _maxRetries)
            {
                session.second.result = ArqResult::Failed;
                break;
            }
            ++pending.retries;
            pending.deadline = now + _timeout;
            due.push_back(pending.frame);
        }
    }
    return due;
}

ArqResult ReliableArq::status(std::uint32_t id) const
{
    auto session = _sessions.find(id);
    return session == _sessions.end() ? ArqResult::Unknown : session->second.result;
}

DdsFrame ReliableArq::makeControl(const DdsFrame& segment, bool acknowledged)
{
    std::uint32_t id = 0;
    std::uint16_t index = 0;
    if (!parseSegment(segment, id, index))
        throw std::invalid_argument("not a transport segment");
    DdsFrame control(segment);
    control.direction = FrameDirection::Down;
    control.primitive = acknowledged ? "transport.ack" : "transport.nack";
    control.payload = {'V', 'A', 1, static_cast<std::uint8_t>(acknowledged ? 1 : 0)};
    put32(control.payload, id);
    put16(control.payload, index);
    return control;
}

bool ReliableArq::parseControl(const DdsFrame& frame, std::uint32_t& id, std::uint16_t& index,
                               bool& acknowledged)
{
    if (frame.payload.size() != 10 || frame.payload[0] != 'V' || frame.payload[1] != 'A' ||
        frame.payload[2] != 1 || frame.payload[3] > 1)
        return false;
    id = get32(frame.payload, 4);
    index = get16(frame.payload, 8);
    acknowledged = frame.payload[3] == 1;
    return true;
}
} // namespace JNVDES100A::VDES
