#include "VDES/LayerDdsEndpoint.h"

#include <fastdds/dds/domain/DomainParticipantFactory.hpp>
#include <fastdds/dds/publisher/Publisher.hpp>
#include <fastdds/dds/subscriber/DataReader.hpp>
#include <fastdds/dds/subscriber/SampleInfo.hpp>
#include <fastdds/dds/subscriber/Subscriber.hpp>
#include <fastdds/dds/topic/Topic.hpp>

#include <array>
#include <map>
#include <mutex>
#include <stdexcept>

namespace JNVDES100A::VDES
{
namespace
{
const std::array<std::string, 7> kLayers = {"mac",       "dls",         "lme",    "network",
                                            "transport", "application", "gateway"};

struct SharedRuntime
{
    std::mutex mutex;
    eprosima::fastdds::dds::DomainParticipant* participant = nullptr;
    eprosima::fastdds::dds::Publisher* publisher = nullptr;
    eprosima::fastdds::dds::Subscriber* subscriber = nullptr;
    unsigned domainId = 0;
    unsigned references = 0;
    std::map<std::string, eprosima::fastdds::dds::Topic*> topics;
};

SharedRuntime& runtime()
{
    static SharedRuntime value;
    return value;
}

std::size_t indexOf(const std::string& id)
{
    for (std::size_t i = 0; i < kLayers.size(); ++i)
        if (kLayers[i] == id)
            return i;
    throw std::invalid_argument("Unknown VDES layer: " + id);
}

std::string input(const std::string& id, const char* direction)
{
    return "JNVDES100A.VDES." + id + "." + direction + ".in.v2";
}
} // namespace

std::string upInputTopic(const std::string& id)
{
    return input(id, "up");
}

std::string downInputTopic(const std::string& id)
{
    return input(id, "down");
}

std::string upOutputTopic(const std::string& id)
{
    const auto i = indexOf(id);
    return i + 1 < kLayers.size() ? upInputTopic(kLayers[i + 1])
                                  : "JNVDES100A.VDES.gateway.egress.v2";
}

std::string downOutputTopic(const std::string& id)
{
    const auto i = indexOf(id);
    return i > 0 ? downInputTopic(kLayers[i - 1]) : "JNVDES100A.VDES.mac.egress.v2";
}

LayerDdsEndpoint::LayerDdsEndpoint(std::string id, IVdesLayerService::Ptr service)
    : _layerId(std::move(id)), _service(std::move(service)), _type(new DdsFramePubSubType)
{
}

LayerDdsEndpoint::~LayerDdsEndpoint()
{
    stop();
}

void LayerDdsEndpoint::start(unsigned domainId)
{
    auto& shared = runtime();
    std::lock_guard<std::mutex> lock(shared.mutex);
    if (shared.participant && shared.domainId != domainId)
        throw std::runtime_error("VDES DDS runtime already uses another domain");
    if (!shared.participant)
    {
        auto pqos = eprosima::fastdds::dds::PARTICIPANT_QOS_DEFAULT;
        pqos.name("jnvdes100a-vdes-stack");
        shared.participant =
            eprosima::fastdds::dds::DomainParticipantFactory::get_instance()->create_participant(
                domainId, pqos);
        if (!shared.participant)
            throw std::runtime_error("Fast-DDS participant creation failed");
        _type.register_type(shared.participant);
        shared.publisher = shared.participant->create_publisher(
            eprosima::fastdds::dds::PUBLISHER_QOS_DEFAULT, nullptr);
        shared.subscriber = shared.participant->create_subscriber(
            eprosima::fastdds::dds::SUBSCRIBER_QOS_DEFAULT, nullptr);
        shared.domainId = domainId;
    }
    if (!shared.publisher || !shared.subscriber)
        throw std::runtime_error("Fast-DDS publisher/subscriber creation failed");
    ++shared.references;
    _runtimeAcquired = true;
    _participant = shared.participant;
    _publisher = shared.publisher;
    _subscriber = shared.subscriber;
    createReader(upInputTopic(_layerId), _upReader);
    createReader(downInputTopic(_layerId), _downReader);
    createWriter(upOutputTopic(_layerId), _upWriter);
    createWriter(downOutputTopic(_layerId), _downWriter);
}

eprosima::fastdds::dds::DomainParticipant* LayerDdsEndpoint::sharedParticipant()
{
    auto& shared = runtime();
    std::lock_guard<std::mutex> lock(shared.mutex);
    return shared.participant;
}

eprosima::fastdds::dds::Topic* LayerDdsEndpoint::sharedTopic(const std::string& name)
{
    auto& shared = runtime();
    std::lock_guard<std::mutex> lock(shared.mutex);
    auto found = shared.topics.find(name);
    return found == shared.topics.end() ? nullptr : found->second;
}

void LayerDdsEndpoint::createReader(const std::string& name,
                                    eprosima::fastdds::dds::DataReader*& reader)
{
    auto& topics = runtime().topics;
    auto found = topics.find(name);
    auto* topic = found == topics.end()
                      ? _participant->create_topic(name, ddsFrameTypeName(),
                                                   eprosima::fastdds::dds::TOPIC_QOS_DEFAULT)
                      : found->second;
    if (found == topics.end() && topic)
        topics.emplace(name, topic);
    if (name == upInputTopic(_layerId))
        _upInTopic = topic;
    else
        _downInTopic = topic;
    auto qos = eprosima::fastdds::dds::DATAREADER_QOS_DEFAULT;
    qos.reliability().kind = eprosima::fastdds::dds::RELIABLE_RELIABILITY_QOS;
    qos.history().kind = eprosima::fastdds::dds::KEEP_LAST_HISTORY_QOS;
    qos.history().depth = 64;
    reader = _subscriber->create_datareader(topic, qos, this);
    if (!reader)
        throw std::runtime_error("Fast-DDS reader creation failed for " + name);
}

void LayerDdsEndpoint::createWriter(const std::string& name,
                                    eprosima::fastdds::dds::DataWriter*& writer)
{
    auto& topics = runtime().topics;
    auto found = topics.find(name);
    auto* topic = found == topics.end()
                      ? _participant->create_topic(name, ddsFrameTypeName(),
                                                   eprosima::fastdds::dds::TOPIC_QOS_DEFAULT)
                      : found->second;
    if (found == topics.end() && topic)
        topics.emplace(name, topic);
    if (name == upOutputTopic(_layerId))
        _upOutTopic = topic;
    else
        _downOutTopic = topic;
    auto qos = eprosima::fastdds::dds::DATAWRITER_QOS_DEFAULT;
    qos.reliability().kind = eprosima::fastdds::dds::RELIABLE_RELIABILITY_QOS;
    qos.history().kind = eprosima::fastdds::dds::KEEP_LAST_HISTORY_QOS;
    qos.history().depth = 64;
    writer = _publisher->create_datawriter(topic, qos, nullptr);
    if (!writer)
        throw std::runtime_error("Fast-DDS writer creation failed for " + name);
}

void LayerDdsEndpoint::on_data_available(eprosima::fastdds::dds::DataReader* reader)
{
    DdsFrame message;
    eprosima::fastdds::dds::SampleInfo info;
    while (reader->take_next_sample(&message, &info) == ReturnCode_t::RETCODE_OK)
        if (info.valid_data)
            forward(message, reader == _upReader);
}

void LayerDdsEndpoint::forward(DdsFrame& message, bool up)
{
    auto outputs = up ? _service->processUp(message) : _service->processDown(message);
    for (auto& output : outputs)
    {
        const bool outputUp = output.direction == FrameDirection::Up;
        output.sourceLayer = _layerId;
        output.targetLayer.clear();
        output.trace.push_back(_layerId + (outputUp ? ":up" : ":down"));
        (outputUp ? _upWriter : _downWriter)->write(&output);
    }
}

void LayerDdsEndpoint::stop()
{
    if (!_participant || !_runtimeAcquired)
        return;
    auto& shared = runtime();
    std::lock_guard<std::mutex> lock(shared.mutex);
    if (_subscriber)
    {
        if (_upReader)
            _subscriber->delete_datareader(_upReader);
        if (_downReader)
            _subscriber->delete_datareader(_downReader);
    }
    if (_publisher)
    {
        if (_upWriter)
            _publisher->delete_datawriter(_upWriter);
        if (_downWriter)
            _publisher->delete_datawriter(_downWriter);
    }
    if (shared.references > 0)
        --shared.references;
    if (shared.references == 0)
    {
        shared.participant->delete_contained_entities();
        eprosima::fastdds::dds::DomainParticipantFactory::get_instance()->delete_participant(
            shared.participant);
        shared.participant = nullptr;
        shared.publisher = nullptr;
        shared.subscriber = nullptr;
        shared.topics.clear();
    }
    _runtimeAcquired = false;
    _participant = nullptr;
    _publisher = nullptr;
    _subscriber = nullptr;
}

} // namespace JNVDES100A::VDES
