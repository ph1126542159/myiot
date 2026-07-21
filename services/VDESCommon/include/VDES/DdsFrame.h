#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <fastdds/dds/topic/TopicDataType.hpp>

namespace JNVDES100A::VDES
{

enum class FrameDirection : std::uint8_t
{
    Up = 0,
    Down = 1
};

struct DdsFrame
{
    std::uint32_t schemaVersion = 2;
    std::uint64_t sequence = 0;
    std::uint64_t timestampNs = 0;
    FrameDirection direction = FrameDirection::Down;
    std::uint8_t priority = 0;
    std::uint8_t channel = 0;
    std::uint16_t slot = 0;
    std::uint8_t slotCount = 1;
    std::uint16_t slotIncrement = 0;
    std::uint8_t reservationCount = 1;
    bool keepSlot = false;
    std::string accessScheme;
    std::string family;
    std::string primitive;
    std::string sourceLayer;
    std::string targetLayer;
    std::vector<std::uint8_t> payload;
    std::vector<std::string> trace;
};

class DdsFramePubSubType final : public eprosima::fastdds::dds::TopicDataType
{
  public:
    DdsFramePubSubType();
    bool serialize(void* data, eprosima::fastrtps::rtps::SerializedPayload_t* payload) override;
    bool deserialize(eprosima::fastrtps::rtps::SerializedPayload_t* payload, void* data) override;
    std::function<std::uint32_t()> getSerializedSizeProvider(void* data) override;
    void* createData() override;
    void deleteData(void* data) override;
    bool getKey(void*, eprosima::fastrtps::rtps::InstanceHandle_t*, bool = false) override;

    bool is_bounded() const override
    {
        return false;
    }

    bool is_plain() const override
    {
        return false;
    }
};

const char* ddsFrameTypeName();

} // namespace JNVDES100A::VDES
