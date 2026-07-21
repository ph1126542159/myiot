#include "VDES/DdsFrame.h"

#include <fastdds/dds/domain/DomainParticipant.hpp>
#include <fastdds/dds/domain/DomainParticipantFactory.hpp>
#include <fastdds/dds/publisher/DataWriter.hpp>
#include <fastdds/dds/publisher/Publisher.hpp>
#include <fastdds/dds/subscriber/DataReader.hpp>
#include <fastdds/dds/subscriber/DataReaderListener.hpp>
#include <fastdds/dds/subscriber/SampleInfo.hpp>
#include <fastdds/dds/subscriber/Subscriber.hpp>
#include <fastdds/dds/topic/Topic.hpp>

#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>

using namespace eprosima::fastdds::dds;
using JNVDES100A::VDES::DdsFrame;
using JNVDES100A::VDES::DdsFramePubSubType;
using JNVDES100A::VDES::ddsFrameTypeName;

class Listener final : public DataReaderListener
{
  public:
    void on_data_available(DataReader* reader) override
    {
        DdsFrame sample;
        SampleInfo info;
        if (reader->take_next_sample(&sample, &info) == ReturnCode_t::RETCODE_OK && info.valid_data)
        {
            std::lock_guard<std::mutex> lock(mutex);
            received = sample.sequence == 1001 &&
                       sample.payload == std::vector<std::uint8_t>({0x56, 0x44, 0x45, 0x53});
            condition.notify_all();
        }
    }

    std::mutex mutex;
    std::condition_variable condition;
    bool received = false;
};

int main()
{
    auto* factory = DomainParticipantFactory::get_instance();
    auto* participant = factory->create_participant(42, PARTICIPANT_QOS_DEFAULT);
    if (!participant)
        return 2;
    TypeSupport type(new DdsFramePubSubType);
    type.register_type(participant);
    auto* topic = participant->create_topic("JNVDES100A.VDES.smoke.v2", ddsFrameTypeName(),
                                            TOPIC_QOS_DEFAULT);
    auto* publisher = participant->create_publisher(PUBLISHER_QOS_DEFAULT, nullptr);
    auto* subscriber = participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT, nullptr);
    Listener listener;
    auto rqos = DATAREADER_QOS_DEFAULT;
    rqos.reliability().kind = RELIABLE_RELIABILITY_QOS;
    auto wqos = DATAWRITER_QOS_DEFAULT;
    wqos.reliability().kind = RELIABLE_RELIABILITY_QOS;
    auto* reader = subscriber->create_datareader(topic, rqos, &listener);
    auto* writer = publisher->create_datawriter(topic, wqos, nullptr);
    if (!reader || !writer)
        return 3;

    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    DdsFrame sample;
    sample.sequence = 1001;
    sample.family = "VDE";
    sample.primitive = "SMOKE.request";
    sample.payload = {0x56, 0x44, 0x45, 0x53};
    if (!writer->write(&sample))
    {
        std::cerr << "VDES_FASTDDS_WRITE_FAIL" << std::endl;
        return 4;
    }

    std::unique_lock<std::mutex> lock(listener.mutex);
    const bool ok = listener.condition.wait_for(lock, std::chrono::seconds(5),
                                                [&] { return listener.received; });
    lock.unlock();
    participant->delete_contained_entities();
    factory->delete_participant(participant);
    std::cout << (ok ? "VDES_FASTDDS_SMOKE_PASS" : "VDES_FASTDDS_SMOKE_FAIL") << std::endl;
    return ok ? 0 : 5;
}
