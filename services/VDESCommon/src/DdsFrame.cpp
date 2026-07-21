#include "VDES/DdsFrame.h"

#include <exception>
#include <fastcdr/Cdr.h>
#include <fastcdr/FastBuffer.h>
#include <iostream>

namespace JNVDES100A::VDES
{
namespace
{
constexpr const char* kTypeName = "JNVDES100A.VDES.Frame.v2";
}

const char* ddsFrameTypeName()
{
    return kTypeName;
}

DdsFramePubSubType::DdsFramePubSubType()
{
    setName(kTypeName);
    m_typeSize = 4U * 1024U * 1024U;
    m_isGetKeyDefined = false;
}

bool DdsFramePubSubType::serialize(void* data,
                                   eprosima::fastrtps::rtps::SerializedPayload_t* payload)
{
    try
    {
        auto& m = *static_cast<DdsFrame*>(data);
        eprosima::fastcdr::FastBuffer buffer(reinterpret_cast<char*>(payload->data),
                                             payload->max_size);
        eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                                   eprosima::fastcdr::Cdr::DDS_CDR);
        payload->encapsulation =
            cdr.endianness() == eprosima::fastcdr::Cdr::BIG_ENDIANNESS ? CDR_BE : CDR_LE;
        cdr.serialize_encapsulation();
        cdr << m.schemaVersion << m.sequence << m.timestampNs
            << static_cast<std::uint8_t>(m.direction) << m.priority << m.channel << m.slot
            << m.slotCount << m.slotIncrement << m.reservationCount << m.keepSlot << m.accessScheme
            << m.family << m.primitive << m.sourceLayer << m.targetLayer << m.payload << m.trace;
        payload->length = static_cast<std::uint32_t>(cdr.getSerializedDataLength());
        return true;
    }
    catch (const std::exception& error)
    {
        std::cerr << "VDES DDS serialization failed: " << error.what() << std::endl;
        return false;
    }
}

bool DdsFramePubSubType::deserialize(eprosima::fastrtps::rtps::SerializedPayload_t* payload,
                                     void* data)
{
    auto& m = *static_cast<DdsFrame*>(data);
    std::uint8_t direction = 0;
    eprosima::fastcdr::FastBuffer buffer(reinterpret_cast<char*>(payload->data), payload->length);
    eprosima::fastcdr::Cdr cdr(buffer, eprosima::fastcdr::Cdr::DEFAULT_ENDIAN,
                               eprosima::fastcdr::Cdr::DDS_CDR);
    cdr.read_encapsulation();
    cdr >> m.schemaVersion >> m.sequence >> m.timestampNs >> direction >> m.priority >> m.channel >>
        m.slot >> m.slotCount >> m.slotIncrement >> m.reservationCount >> m.keepSlot >>
        m.accessScheme >> m.family >> m.primitive >> m.sourceLayer >> m.targetLayer >> m.payload >>
        m.trace;
    m.direction = direction == 0 ? FrameDirection::Up : FrameDirection::Down;
    return true;
}

std::function<std::uint32_t()> DdsFramePubSubType::getSerializedSizeProvider(void* data)
{
    auto* m = static_cast<DdsFrame*>(data);
    return [m]()
    {
        std::size_t size = 4096 + m->accessScheme.size() + m->family.size() + m->primitive.size() +
                           m->sourceLayer.size() + m->targetLayer.size() + m->payload.size();
        for (const auto& item : m->trace)
            size += item.size() + 8;
        return static_cast<std::uint32_t>(size);
    };
}

void* DdsFramePubSubType::createData()
{
    return new DdsFrame;
}

void DdsFramePubSubType::deleteData(void* data)
{
    delete static_cast<DdsFrame*>(data);
}

bool DdsFramePubSubType::getKey(void*, eprosima::fastrtps::rtps::InstanceHandle_t*, bool)
{
    return false;
}

} // namespace JNVDES100A::VDES
