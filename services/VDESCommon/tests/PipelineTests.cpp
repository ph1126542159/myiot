#include "AivdmAssembler.h"
#include "ApplicationService.h"
#include "AsmMessageParser.h"
#include "DlsCodec.h"
#include "DlsService.h"
#include "GatewayService.h"
#include "Iec61162Codec.h"
#include "LmeService.h"
#include "MacService.h"
#include "NetworkService.h"
#include "TransportService.h"
#include "VdeTerMessageCodec.h"

#include <cstdlib>
#include <iostream>
#include <iterator>
#include <numeric>
#include <optional>

using namespace JNVDES100A::VDES;

namespace
{
void require(bool value, const char* message)
{
    if (!value)
    {
        std::cerr << "FAIL: " << message << std::endl;
        std::exit(1);
    }
}

std::vector<DdsFrame> apply(IVdesLayerService& service, std::vector<DdsFrame> input, bool up)
{
    std::vector<DdsFrame> output;
    for (auto& frame : input)
    {
        frame.direction = up ? FrameDirection::Up : FrameDirection::Down;
        auto produced = up ? service.processUp(frame) : service.processDown(frame);
        for (auto& item : produced)
            if ((item.direction == FrameDirection::Up) == up)
                output.push_back(std::move(item));
    }
    return output;
}

void putBits(std::vector<std::uint8_t>& data, std::size_t start, std::size_t count,
             std::uint32_t value)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto position = start + count - 1 - i;
        const auto mask = std::uint8_t(1U << (7 - position % 8));
        if ((value >> i) & 1U)
            data[position / 8] |= mask;
        else
            data[position / 8] &= static_cast<std::uint8_t>(~mask);
    }
}
} // namespace

int main()
{
    GatewayService gateway;
    ApplicationService application;
    TransportService transport;
    NetworkService network;
    LmeService lme;
    DlsService dls;
    MacService mac;

    std::vector<std::uint8_t> original(300);
    std::iota(original.begin(), original.end(), 0);
    original[0] = 1U << 2; // AIS message type 1.
    auto ingressSentences = Iec61162Codec::encodeAivdmFragments(original, 60, "7");
    require(ingressSentences.size() > 1, "multipart ingress generated");

    std::vector<DdsFrame> frames;
    for (const auto& sentence : ingressSentences)
    {
        DdsFrame input;
        input.sequence = 7001;
        input.slot = 100;
        input.accessScheme = "RATDMA";
        const auto wire = Iec61162Codec::encode(sentence);
        input.payload.assign(wire.begin(), wire.end());
        auto output = gateway.processDown(input);
        frames.insert(frames.end(), std::make_move_iterator(output.begin()),
                      std::make_move_iterator(output.end()));
    }
    require(frames.size() == 1 && frames.front().payload == original,
            "gateway multipart downlink assembly");

    frames = apply(application, std::move(frames), false);
    frames = apply(transport, std::move(frames), false);
    require(frames.size() == 2, "transport splits end-to-end payload");
    frames = apply(network, std::move(frames), false);
    frames = apply(lme, std::move(frames), false);
    frames = apply(dls, std::move(frames), false);
    frames = apply(mac, std::move(frames), false);
    require(frames.size() == 2, "seven-layer downlink reaches MAC egress");

    frames = apply(mac, std::move(frames), true);
    frames = apply(dls, std::move(frames), true);
    frames = apply(lme, std::move(frames), true);
    frames = apply(network, std::move(frames), true);
    frames = apply(transport, std::move(frames), true);
    require(frames.size() == 1 && frames.front().payload == original,
            "transport reassembles looped air frames");
    frames = apply(application, std::move(frames), true);
    frames = apply(gateway, std::move(frames), true);
    require(frames.size() > 1, "gateway produces multipart uplink");

    AivdmAssembler verifier;
    std::optional<std::vector<std::uint8_t>> recovered;
    for (const auto& frame : frames)
    {
        const std::string wire(frame.payload.begin(), frame.payload.end());
        auto sentence = Iec61162Codec::parse(wire);
        require(sentence.has_value(), "gateway egress IEC61162 checksum");
        auto value = verifier.accept(*sentence);
        if (value)
            recovered = std::move(value);
    }
    require(recovered && *recovered == original, "seven-layer round trip payload equality");

    VdeTerMessage vdeMessage;
    vdeMessage.type = VdeTerMessageType::ShortDataAcknowledged;
    vdeMessage.sourceId = 0x12345678;
    vdeMessage.destinationId = 0x87654321;
    vdeMessage.sessionId = 0;
    vdeMessage.retransmissionNumber = 4;
    vdeMessage.payload.resize(400);
    std::iota(vdeMessage.payload.begin(), vdeMessage.payload.end(), 0);
    auto encodedVde = VdeTerMessageCodec::encode(vdeMessage);
    require(encodedVde.has_value(), "VDE-TER short data encoded");
    DdsFrame vdeInput;
    vdeInput.sequence = 7002;
    vdeInput.slot = 200;
    vdeInput.family = "VDE";
    vdeInput.accessScheme = "RATDMA";
    vdeInput.payload = *encodedVde;
    auto vdeFrames = gateway.processDown(vdeInput);
    require(vdeFrames.size() == 1 && vdeFrames[0].primitive == "VDE.binary",
            "gateway accepts VDE binary ingress");
    vdeFrames = apply(application, std::move(vdeFrames), false);
    require(vdeFrames[0].primitive == "VDE.message.92", "application classifies VDE message");
    vdeFrames = apply(transport, std::move(vdeFrames), false);
    require(vdeFrames.size() == 3, "transport segments VDE-TER payload");
    vdeFrames = apply(network, std::move(vdeFrames), false);
    vdeFrames = apply(lme, std::move(vdeFrames), false);
    vdeFrames = apply(dls, std::move(vdeFrames), false);
    vdeFrames = apply(mac, std::move(vdeFrames), false);
    require(vdeFrames.size() == 3, "VDE-TER downlink reaches MAC egress");
    vdeFrames = apply(mac, std::move(vdeFrames), true);
    vdeFrames = apply(dls, std::move(vdeFrames), true);
    vdeFrames = apply(lme, std::move(vdeFrames), true);
    vdeFrames = apply(network, std::move(vdeFrames), true);
    vdeFrames = apply(transport, std::move(vdeFrames), true);
    vdeFrames = apply(application, std::move(vdeFrames), true);
    vdeFrames = apply(gateway, std::move(vdeFrames), true);
    require(vdeFrames.size() == 1 && vdeFrames[0].payload == *encodedVde,
            "VDE-TER seven-layer byte-identical round trip");
    auto recoveredVde = VdeTerMessageCodec::decode(vdeFrames[0].payload);
    require(recoveredVde && recoveredVde->sourceId == vdeMessage.sourceId &&
                recoveredVde->destinationId == vdeMessage.destinationId &&
                recoveredVde->retransmissionNumber == 4 &&
                recoveredVde->payload == vdeMessage.payload,
            "VDE-TER fields survive seven-layer round trip");

    std::vector<std::uint8_t> asmPayload(25, 0);
    putBits(asmPayload, 0, 4, 2);
    putBits(asmPayload, 5, 2, 1);
    putBits(asmPayload, 7, 6, 31);
    putBits(asmPayload, 13, 32, 0x24681357);
    putBits(asmPayload, 45, 11, 144);
    putBits(asmPayload, 56, 10, 366);
    putBits(asmPayload, 66, 6, 42);
    for (std::size_t i = 0; i < 16; ++i)
        asmPayload[9 + i] = static_cast<std::uint8_t>(0xa0 + i);
    DdsFrame asmInput;
    asmInput.sequence = 7003;
    asmInput.slot = 300;
    asmInput.family = "ASM";
    asmInput.accessScheme = "RATDMA";
    asmInput.payload = asmPayload;
    auto asmFrames = gateway.processDown(asmInput);
    asmFrames = apply(application, std::move(asmFrames), false);
    require(asmFrames.size() == 1 && asmFrames[0].primitive == "ASM.message.2",
            "application classifies ASM message");
    asmFrames = apply(transport, std::move(asmFrames), false);
    asmFrames = apply(network, std::move(asmFrames), false);
    asmFrames = apply(lme, std::move(asmFrames), false);
    asmFrames = apply(dls, std::move(asmFrames), false);
    asmFrames = apply(mac, std::move(asmFrames), false);
    asmFrames = apply(mac, std::move(asmFrames), true);
    asmFrames = apply(dls, std::move(asmFrames), true);
    asmFrames = apply(lme, std::move(asmFrames), true);
    asmFrames = apply(network, std::move(asmFrames), true);
    asmFrames = apply(transport, std::move(asmFrames), true);
    asmFrames = apply(application, std::move(asmFrames), true);
    asmFrames = apply(gateway, std::move(asmFrames), true);
    require(asmFrames.size() == 1 && asmFrames[0].payload == asmPayload,
            "ASM seven-layer byte-identical round trip");
    auto recoveredAsm = AsmMessageParser::parseDataMessage(asmFrames[0].payload, 200);
    require(recoveredAsm && recoveredAsm->header.sourceId == 0x24681357 &&
                recoveredAsm->designatedAreaCode == 366 && recoveredAsm->functionIdentifier == 42 &&
                recoveredAsm->applicationBitCount == 128,
            "ASM fields survive seven-layer round trip");

    VdeTerRuntimeConfiguration runtimeConfiguration;
    for (std::size_t channel = 0; channel < VdeTerRuntimeConfiguration::ChannelCount; ++channel)
        for (std::size_t slot = 0; slot < VdeTerRuntimeConfiguration::SlotsPerFrame; ++slot)
            if (slot % 15 < 2)
                runtimeConfiguration.randomAccessSlots[channel].set(slot);
            else
                runtimeConfiguration.dataSlots[channel].set(slot);
    NetworkService configuredNetworkService;
    LmeService configuredLmeService;
    MacService configuredMacService;
    configuredNetworkService.applyVdeConfiguration(runtimeConfiguration);
    configuredLmeService.applyVdeConfiguration(runtimeConfiguration);
    configuredMacService.applyVdeConfiguration(runtimeConfiguration);
    DdsFrame configuredFrame;
    configuredFrame.family = "VDE";
    configuredFrame.slot = 0;
    configuredFrame.slotCount = 1;
    configuredFrame.accessScheme = "SOTDMA";
    auto configuredFrames = configuredNetworkService.processDown(configuredFrame);
    require(configuredFrames.size() == 1 && configuredFrames[0].slot % 15 >= 2,
            "Network Service applies authenticated bulletin slot map");
    configuredFrames = configuredLmeService.processDown(configuredFrames[0]);
    require(configuredFrames.size() == 1 && configuredFrames[0].slot % 15 >= 2,
            "LME Service applies authenticated bulletin slot map");
    configuredFrames = configuredMacService.processDown(configuredFrames[0]);
    require(configuredFrames.size() == 1 && configuredFrames[0].slot % 15 >= 2,
            "MAC Service applies authenticated bulletin slot map");

    VdeTerMessage airStart;
    airStart.type = VdeTerMessageType::StartFragment;
    airStart.sourceId = 0x10101010;
    airStart.destinationId = 0x20202020;
    airStart.fragmentCount = 3;
    airStart.fragmentNumber = 254;
    airStart.continueResourceUsage = true;
    airStart.payload = {1, 2};
    VdeTerMessage airMiddle = airStart;
    airMiddle.type = VdeTerMessageType::ContinuationFragment;
    airMiddle.fragmentNumberInFrame = 2;
    airMiddle.fragmentNumber = 255;
    airMiddle.payload = {3, 4};
    VdeTerMessage airEnd = airStart;
    airEnd.type = VdeTerMessageType::EndFragment;
    airEnd.fragmentNumber = 0;
    airEnd.continueResourceUsage = false;
    airEnd.payload = {5, 6};
    auto makeAirFrame = [](const VdeTerMessage& message)
    {
        DdsFrame frame;
        frame.direction = FrameDirection::Up;
        frame.family = "VDE";
        frame.slot = 1500;
        auto encoded = VdeTerMessageCodec::encode(message);
        frame.payload = DlsCodec::encodeVdes(*encoded);
        return frame;
    };
    DlsService sessionDls;
    auto startOutputs = sessionDls.processUp(makeAirFrame(airStart));
    auto endOutputs = sessionDls.processUp(makeAirFrame(airEnd));
    require(startOutputs.size() == 1 && startOutputs[0].direction == FrameDirection::Down &&
                endOutputs.size() == 1 && endOutputs[0].direction == FrameDirection::Down,
            "DLS emits ACK/NACK control while VDE session is incomplete");
    auto decodedNackFrame = DlsCodec::decodeVdes(endOutputs[0].payload);
    auto decodedNack =
        decodedNackFrame ? VdeTerMessageCodec::decode(*decodedNackFrame) : std::nullopt;
    require(decodedNack && decodedNack->type == VdeTerMessageType::Acknowledgement &&
                decodedNack->acknowledgementMasks[2] == 0x0002,
            "DLS generated message 13 identifies missing middle fragment");
    auto middleOutputs = sessionDls.processUp(makeAirFrame(airMiddle));
    require(middleOutputs.size() == 2 && middleOutputs[0].direction == FrameDirection::Down &&
                middleOutputs[1].direction == FrameDirection::Up &&
                middleOutputs[1].primitive == "VDE.session.data" &&
                middleOutputs[1].payload == std::vector<std::uint8_t>({1, 2, 3, 4, 5, 6}),
            "DLS reassembles VDE air fragments and emits application payload");
    auto classifiedSession = application.processUp(middleOutputs[1]);
    require(classifiedSession.size() == 1 && classifiedSession[0].primitive == "VDE.session.data",
            "application preserves reassembled VDE session primitive");

    VdeTerMessage airResourceRequest;
    airResourceRequest.type = VdeTerMessageType::ResourceRequest;
    airResourceRequest.originalSourceId = 0x11110000;
    airResourceRequest.nodeSourceId = 0x11110000;
    airResourceRequest.nodeDestinationId = 0x22220000;
    airResourceRequest.originalDestinationId = 0x22220000;
    airResourceRequest.terminalCapabilities = 2;
    auto encodedResourceRequest = VdeTerMessageCodec::encode(airResourceRequest);
    DdsFrame resourceRequestFrame;
    resourceRequestFrame.family = "VDE";
    resourceRequestFrame.slot = 0;
    resourceRequestFrame.payload = *encodedResourceRequest;
    DlsService resourceDls;
    auto transmittedRequest = resourceDls.processDown(resourceRequestFrame);
    require(transmittedRequest.size() == 1 &&
                DlsCodec::decodeVdes(transmittedRequest[0].payload) == encodedResourceRequest,
            "DLS starts and transmits VDE resource request");
    VdeTerMessage unrelatedAck;
    unrelatedAck.type = VdeTerMessageType::Acknowledgement;
    unrelatedAck.sourceId = 0x22220000;
    unrelatedAck.destinationId = 0x11110000;
    auto encodedUnrelatedAck = VdeTerMessageCodec::encode(unrelatedAck);
    DdsFrame timeoutTick;
    timeoutTick.direction = FrameDirection::Up;
    timeoutTick.family = "VDE";
    timeoutTick.slot = 45;
    timeoutTick.payload = DlsCodec::encodeVdes(*encodedUnrelatedAck);
    auto retryOutputs = resourceDls.processUp(timeoutTick);
    require(retryOutputs.size() == 2 && retryOutputs[0].direction == FrameDirection::Down &&
                retryOutputs[0].primitive == "VDE.message.90.retry" &&
                retryOutputs[1].direction == FrameDirection::Up,
            "DLS emits frame-based resource request retry");
    auto retryPayload = DlsCodec::decodeVdes(retryOutputs[0].payload);
    auto retryMessage = retryPayload ? VdeTerMessageCodec::decode(*retryPayload) : std::nullopt;
    require(retryMessage && retryMessage->type == VdeTerMessageType::ResourceRequest &&
                retryMessage->originalSourceId == 0x11110000,
            "DLS retry preserves VDE resource request fields");
    std::cout << "VDES_SEVEN_LAYER_PIPELINE_PASS" << std::endl;
    return 0;
}
