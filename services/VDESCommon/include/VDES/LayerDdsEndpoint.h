#pragma once

#include "VDES/DdsFrame.h"
#include "VDES/IVdesLayerService.h"

#include <fastdds/dds/domain/DomainParticipant.hpp>
#include <fastdds/dds/publisher/DataWriter.hpp>
#include <fastdds/dds/subscriber/DataReaderListener.hpp>
#include <fastdds/dds/topic/TypeSupport.hpp>

#include <memory>
#include <string>

namespace JNVDES100A::VDES
{

class LayerDdsEndpoint final : public eprosima::fastdds::dds::DataReaderListener
{
  public:
    LayerDdsEndpoint(std::string layerId, IVdesLayerService::Ptr service);
    ~LayerDdsEndpoint() override;
    void start(unsigned domainId = 42);
    void stop();
    static eprosima::fastdds::dds::DomainParticipant* sharedParticipant();
    static eprosima::fastdds::dds::Topic* sharedTopic(const std::string& name);
    void on_data_available(eprosima::fastdds::dds::DataReader* reader) override;

  private:
    void createReader(const std::string& topicName, eprosima::fastdds::dds::DataReader*& reader);
    void createWriter(const std::string& topicName, eprosima::fastdds::dds::DataWriter*& writer);
    void forward(DdsFrame& message, bool up);

    std::string _layerId;
    IVdesLayerService::Ptr _service;
    eprosima::fastdds::dds::TypeSupport _type;
    eprosima::fastdds::dds::DomainParticipant* _participant = nullptr;
    eprosima::fastdds::dds::Publisher* _publisher = nullptr;
    eprosima::fastdds::dds::Subscriber* _subscriber = nullptr;
    eprosima::fastdds::dds::Topic* _upInTopic = nullptr;
    eprosima::fastdds::dds::Topic* _downInTopic = nullptr;
    eprosima::fastdds::dds::Topic* _upOutTopic = nullptr;
    eprosima::fastdds::dds::Topic* _downOutTopic = nullptr;
    eprosima::fastdds::dds::DataReader* _upReader = nullptr;
    eprosima::fastdds::dds::DataReader* _downReader = nullptr;
    eprosima::fastdds::dds::DataWriter* _upWriter = nullptr;
    eprosima::fastdds::dds::DataWriter* _downWriter = nullptr;
    bool _runtimeAcquired = false;
};

std::string upInputTopic(const std::string& layerId);
std::string downInputTopic(const std::string& layerId);
std::string upOutputTopic(const std::string& layerId);
std::string downOutputTopic(const std::string& layerId);

} // namespace JNVDES100A::VDES
