#include "AccessScheduler.h"
#include "AivdmAssembler.h"
#include "AsmMessageParser.h"
#include "DlsCodec.h"
#include "Iec61162Codec.h"
#include "LinkIdCodec.h"
#include "MessageParser.h"
#include "NetworkScheduler.h"
#include "ReliableArq.h"
#include "SegmentCodec.h"
#include "SlotTable.h"
#include "VdeTerBulletinAssembler.h"
#include "VdeTerBulletinCodec.h"
#include "VdeTerBulletinStore.h"
#include "VdeTerMessageCodec.h"
#include "VdeTerPkiAuthenticator.h"
#include "VdeTerResourceController.h"
#include "VdeTerSessionManager.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numeric>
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

void putBits(std::vector<std::uint8_t>& data, std::size_t start, std::size_t count,
             std::uint32_t value)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto bit = start + i;
        const auto mask = std::uint8_t(1U << (7 - bit % 8));
        if ((value >> (count - 1 - i)) & 1U)
            data[bit / 8] |= mask;
        else
            data[bit / 8] &= ~mask;
    }
}

void putSixBitText(std::vector<std::uint8_t>& data, std::size_t start, std::size_t characters,
                   const std::string& text)
{
    for (std::size_t i = 0; i < characters; ++i)
    {
        const auto character = i < text.size() ? static_cast<unsigned char>(text[i]) : '@';
        const auto value = character >= 64 ? character - 64 : character;
        putBits(data, start + i * 6, 6, value);
    }
}

class TestBulletinAuthenticator : public VdeTerBulletinCodec::Authenticator
{
  public:
    explicit TestBulletinAuthenticator(bool accept) : _accept(accept) {}

    bool verify(const std::vector<std::uint8_t>& authenticatedBytes,
                const std::array<std::uint8_t, 6>& fingerprint,
                const std::array<std::uint8_t, 64>& signature) const override
    {
        return _accept && !authenticatedBytes.empty() && fingerprint[0] == 1 &&
               signature[0] == 0x40;
    }

  private:
    bool _accept;
};
} // namespace

int main()
{
    const std::vector<std::uint8_t> check = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    require(DlsCodec::crc16X25(check) == 0x906e, "CRC-16/X-25 vector");
    require(DlsCodec::crc32IsoHdlc(check) == 0xcbf43926, "CRC-32/ISO-HDLC vector");
    const std::vector<std::uint8_t> stuffed = {0xff, 0xf8, 0x7e, 0x00, 0xff};
    auto ais = DlsCodec::encodeAis(stuffed);
    auto aisDecoded = DlsCodec::decodeAis(ais);
    require(aisDecoded && *aisDecoded == stuffed, "AIS FCS and bit stuffing round trip");
    auto vde = DlsCodec::encodeVdes(stuffed);
    auto vdeDecoded = DlsCodec::decodeVdes(vde);
    require(vdeDecoded && *vdeDecoded == stuffed, "VDE CRC32 round trip");
    vde[0] ^= 1;
    require(!DlsCodec::decodeVdes(vde), "VDE CRC32 detects corruption");

    DdsFrame large;
    large.sequence = 77;
    large.family = "VDE";
    large.primitive = "payload";
    large.payload.resize(500);
    std::iota(large.payload.begin(), large.payload.end(), 0);
    SegmentCodec segments(192);
    auto parts = segments.segment(large);
    require(parts.size() == 3, "transport segmentation count");
    std::optional<DdsFrame> assembled;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it)
    {
        auto candidate = segments.accept(*it);
        if (candidate)
            assembled = std::move(candidate);
    }
    require(assembled && assembled->payload == large.payload, "transport out-of-order reassembly");

    const auto now = std::chrono::steady_clock::now();
    ReliableArq arq(std::chrono::milliseconds(10), 2);
    arq.track(parts, now);
    require(arq.status(77) == ArqResult::Pending, "ARQ pending state");
    auto retries = arq.poll(now + std::chrono::milliseconds(11));
    require(retries.size() == parts.size(), "ARQ timeout retransmits all unacknowledged segments");
    for (std::size_t i = 0; i < parts.size(); ++i)
        require(arq.acknowledge(77, static_cast<std::uint16_t>(i)), "ARQ ACK accepted");
    require(arq.status(77) == ArqResult::Delivered, "ARQ delivered state");

    ReliableArq failedArq(std::chrono::milliseconds(10), 1);
    failedArq.track(parts, now);
    require(!failedArq.poll(now + std::chrono::milliseconds(11)).empty(), "ARQ first retry");
    failedArq.poll(now + std::chrono::milliseconds(22));
    require(failedArq.status(77) == ArqResult::Failed, "ARQ retry exhaustion");
    auto ack = ReliableArq::makeControl(parts.front(), true);
    std::uint32_t ackId = 0;
    std::uint16_t ackIndex = 0;
    bool ackValue = false;
    require(ReliableArq::parseControl(ack, ackId, ackIndex, ackValue) && ackValue && ackId == 77 &&
                ackIndex == 0,
            "ARQ control frame round trip");

    SlotTable table;
    require(table.reserve(0, 2249, 2, SlotOwner::OwnReservation, 2), "LME circular reservation");
    require(table.get(0, 0).owner == SlotOwner::OwnReservation, "LME wrap slot");
    table.advanceFrame();
    require(table.get(0, 0).timeout == 1, "LME timeout decrement");
    table.advanceFrame();
    require(table.get(0, 0).owner == SlotOwner::Free, "LME timeout release");

    AccessScheduler access;
    DdsFrame request;
    request.channel = 0;
    request.slot = 100;
    request.slotCount = 1;
    request.sequence = 9;
    for (const char* scheme : {"SOTDMA", "ITDMA", "RATDMA", "FATDMA", "CSTDMA"})
    {
        request.accessScheme = scheme;
        auto slot = access.select(request);
        require(slot.has_value(), scheme);
        request.slot = std::uint16_t((*slot + 10) % 2250);
    }
    request.accessScheme = "CSTDMA";
    request.slotCount = 2;
    require(!access.select(request), "CSTDMA single-slot constraint");

    NetworkScheduler network;
    DdsFrame aisFrame;
    aisFrame.family = "AIS";
    aisFrame.slot = 10;
    auto aisScheduled = network.schedule(aisFrame);
    require(aisScheduled && aisScheduled->priority == 0 && aisScheduled->channel < 2,
            "AIS priority/channel");
    DdsFrame asmFrame;
    asmFrame.family = "ASM";
    asmFrame.slot = 10;
    auto asmScheduled = network.schedule(asmFrame);
    require(asmScheduled && asmScheduled->priority == 1 && asmScheduled->channel >= 2 &&
                asmScheduled->channel < 4,
            "ASM priority/channel");

    std::vector<std::uint8_t> aisHeader(5, 0);
    const std::uint32_t mmsi = 123456789;
    aisHeader[0] = 1U << 2;
    for (unsigned i = 0; i < 30; ++i)
        if ((mmsi >> (29 - i)) & 1U)
        {
            const auto bit = 8 + i;
            aisHeader[bit / 8] |= std::uint8_t(1U << (7 - bit % 8));
        }
    auto header = MessageParser::parseAisHeader(aisHeader);
    require(header && header->messageType == 1 && header->mmsi == mmsi, "AIS common header parse");

    std::vector<std::uint8_t> position(21, 0);
    putBits(position, 0, 6, 1);
    putBits(position, 8, 30, mmsi);
    putBits(position, 38, 4, 5);
    putBits(position, 42, 8, static_cast<std::uint8_t>(-10));
    putBits(position, 50, 10, 123);
    putBits(position, 60, 1, 1);
    putBits(position, 61, 28, static_cast<std::uint32_t>(-73987500));
    putBits(position, 89, 27, 24407400);
    putBits(position, 116, 12, 2712);
    putBits(position, 128, 9, 270);
    putBits(position, 137, 6, 45);
    putBits(position, 148, 1, 1);
    putBits(position, 149, 19, 0x23456);
    auto report = MessageParser::parsePositionReport(position);
    require(report && report->navigationalStatus == 5 && report->rateOfTurn == -10 &&
                report->speedOverGroundTenths == 123 && report->positionAccuracy &&
                report->longitudeDegrees && report->latitudeDegrees &&
                std::abs(*report->longitudeDegrees + 123.3125) < 0.000001 &&
                std::abs(*report->latitudeDegrees - 40.679) < 0.000001 &&
                report->courseOverGroundTenths == 2712 && report->trueHeadingDegrees == 270 &&
                report->utcSecond == 45 && report->raim && report->communicationState == 0x23456,
            "AIS messages 1/2/3 position fields");

    std::vector<std::uint8_t> classB(21, 0);
    putBits(classB, 0, 6, 18);
    putBits(classB, 8, 30, mmsi);
    putBits(classB, 46, 10, 88);
    putBits(classB, 57, 28, 7200000);
    putBits(classB, 85, 27, -1800000);
    putBits(classB, 112, 12, 900);
    putBits(classB, 124, 9, 90);
    putBits(classB, 133, 6, 30);
    putBits(classB, 141, 1, 1);
    putBits(classB, 146, 1, 1);
    putBits(classB, 148, 1, 1);
    auto classBReport = MessageParser::parseClassBPositionReport(classB);
    require(classBReport && classBReport->csUnit && classBReport->assignedMode &&
                classBReport->itdmaCommunicationState && classBReport->longitudeDegrees &&
                *classBReport->longitudeDegrees == 12.0 && classBReport->latitudeDegrees &&
                *classBReport->latitudeDegrees == -3.0,
            "AIS message 18 fields");

    std::vector<std::uint8_t> management(20, 0);
    putBits(management, 0, 6, 20);
    putBits(management, 8, 30, mmsi);
    putBits(management, 40, 12, 25);
    putBits(management, 52, 4, 3);
    putBits(management, 56, 3, 5);
    putBits(management, 59, 11, 225);
    auto linkManagement = MessageParser::parseDataLinkManagement(management);
    require(linkManagement && linkManagement->reservations[0] &&
                linkManagement->reservations[0]->offset == 25 &&
                linkManagement->reservations[0]->slotCount == 3 &&
                linkManagement->reservations[0]->timeoutMinutes == 5 &&
                linkManagement->reservations[0]->increment == 225,
            "AIS message 20 reservation fields");

    std::vector<std::uint8_t> staticVoyage(53, 0);
    putBits(staticVoyage, 0, 6, 5);
    putBits(staticVoyage, 8, 30, mmsi);
    putBits(staticVoyage, 38, 2, 2);
    putBits(staticVoyage, 40, 30, 9876543);
    putSixBitText(staticVoyage, 70, 7, "CALL123");
    putSixBitText(staticVoyage, 112, 20, "JNVDES TEST VESSEL");
    putBits(staticVoyage, 232, 8, 70);
    putBits(staticVoyage, 240, 9, 100);
    putBits(staticVoyage, 249, 9, 25);
    putBits(staticVoyage, 258, 6, 8);
    putBits(staticVoyage, 264, 6, 7);
    putBits(staticVoyage, 270, 4, 3);
    putBits(staticVoyage, 274, 4, 12);
    putBits(staticVoyage, 278, 5, 31);
    putBits(staticVoyage, 283, 5, 23);
    putBits(staticVoyage, 288, 6, 59);
    putBits(staticVoyage, 294, 8, 85);
    putSixBitText(staticVoyage, 302, 20, "OSLO");
    putBits(staticVoyage, 422, 1, 0);
    auto voyage = MessageParser::parseStaticVoyageData(staticVoyage);
    require(voyage && voyage->aisVersion == 2 && voyage->imoNumber == 9876543 &&
                voyage->callSign == "CALL123" && voyage->vesselName == "JNVDES TEST VESSEL" &&
                voyage->shipType == 70 && voyage->dimensionToBow == 100 &&
                voyage->dimensionToStern == 25 && voyage->dimensionToPort == 8 &&
                voyage->dimensionToStarboard == 7 && voyage->positionFixType == 3 &&
                voyage->etaMonth == 12 && voyage->etaDay == 31 && voyage->etaHour == 23 &&
                voyage->etaMinute == 59 && voyage->draughtTenthsMetre == 85 &&
                voyage->destination == "OSLO" && !voyage->dteNotAvailable,
            "AIS message 5 static and voyage fields");

    std::vector<std::uint8_t> binaryAddressed(13, 0);
    putBits(binaryAddressed, 0, 6, 6);
    putBits(binaryAddressed, 8, 30, mmsi);
    putBits(binaryAddressed, 38, 2, 2);
    putBits(binaryAddressed, 40, 30, 987654321);
    putBits(binaryAddressed, 70, 1, 1);
    putBits(binaryAddressed, 72, 10, 366);
    putBits(binaryAddressed, 82, 6, 22);
    putBits(binaryAddressed, 88, 16, 0xa55a);
    auto binary6 = MessageParser::parseBinaryMessage(binaryAddressed, 104);
    require(binary6 && binary6->sequenceNumber == 2 && binary6->destinationMmsi == 987654321 &&
                binary6->retransmit && binary6->designatedAreaCode == 366 &&
                binary6->functionIdentifier == 22 && binary6->applicationBitCount == 16 &&
                binary6->applicationData == std::vector<std::uint8_t>({0xa5, 0x5a}),
            "AIS message 6 addressed binary fields");

    std::vector<std::uint8_t> binaryBroadcast(9, 0);
    putBits(binaryBroadcast, 0, 6, 8);
    putBits(binaryBroadcast, 8, 30, mmsi);
    putBits(binaryBroadcast, 40, 10, 1);
    putBits(binaryBroadcast, 50, 6, 31);
    putBits(binaryBroadcast, 56, 13, 0x1234);
    auto binary8 = MessageParser::parseBinaryMessage(binaryBroadcast, 69);
    require(binary8 && !binary8->destinationMmsi && binary8->designatedAreaCode == 1 &&
                binary8->functionIdentifier == 31 && binary8->applicationBitCount == 13 &&
                binary8->applicationData.size() == 2 && binary8->applicationData[0] == 0x91 &&
                binary8->applicationData[1] == 0xa0,
            "AIS message 8 broadcast binary fields and partial byte");

    std::vector<std::uint8_t> acknowledgement(17, 0);
    putBits(acknowledgement, 0, 6, 7);
    putBits(acknowledgement, 8, 30, mmsi);
    putBits(acknowledgement, 40, 30, 111222333);
    putBits(acknowledgement, 70, 2, 1);
    putBits(acknowledgement, 72, 30, 444555666);
    putBits(acknowledgement, 102, 2, 3);
    auto ack7 = MessageParser::parseAcknowledgement(acknowledgement, 104);
    require(ack7 && ack7->acknowledgements[0] && ack7->acknowledgements[1] &&
                ack7->acknowledgements[0]->destinationMmsi == 111222333 &&
                ack7->acknowledgements[0]->sequenceNumber == 1 &&
                ack7->acknowledgements[1]->destinationMmsi == 444555666 &&
                ack7->acknowledgements[1]->sequenceNumber == 3 && !ack7->acknowledgements[2],
            "AIS messages 7/13 acknowledgement units");

    std::vector<std::uint8_t> addressedSafety(15, 0);
    putBits(addressedSafety, 0, 6, 12);
    putBits(addressedSafety, 8, 30, mmsi);
    putBits(addressedSafety, 38, 2, 3);
    putBits(addressedSafety, 40, 30, 987654321);
    putSixBitText(addressedSafety, 72, 8, "MAYDAY");
    auto safety12 = MessageParser::parseSafetyText(addressedSafety, 120);
    require(safety12 && safety12->sequenceNumber == 3 && safety12->destinationMmsi == 987654321 &&
                safety12->text == "MAYDAY",
            "AIS message 12 addressed safety text");

    std::vector<std::uint8_t> broadcastSafety(11, 0);
    putBits(broadcastSafety, 0, 6, 14);
    putBits(broadcastSafety, 8, 30, mmsi);
    putSixBitText(broadcastSafety, 40, 8, "SECURITE");
    auto safety14 = MessageParser::parseSafetyText(broadcastSafety, 88);
    require(safety14 && !safety14->destinationMmsi && safety14->text == "SECURITE",
            "AIS message 14 broadcast safety text");

    std::vector<std::uint8_t> staticPartA(20, 0);
    putBits(staticPartA, 0, 6, 24);
    putBits(staticPartA, 8, 30, mmsi);
    putBits(staticPartA, 38, 2, 0);
    putSixBitText(staticPartA, 40, 20, "VDES CLASS B");
    auto partA = MessageParser::parseStaticDataReport(staticPartA);
    require(partA && partA->partNumber == 0 && partA->vesselName == "VDES CLASS B",
            "AIS message 24 part A");

    std::vector<std::uint8_t> staticPartB(21, 0);
    putBits(staticPartB, 0, 6, 24);
    putBits(staticPartB, 8, 30, mmsi);
    putBits(staticPartB, 38, 2, 1);
    putBits(staticPartB, 40, 8, 37);
    putSixBitText(staticPartB, 48, 7, "VENDOR1");
    putSixBitText(staticPartB, 90, 7, "CALLB24");
    putBits(staticPartB, 132, 9, 12);
    putBits(staticPartB, 141, 9, 8);
    putBits(staticPartB, 150, 6, 3);
    putBits(staticPartB, 156, 6, 4);
    auto partB = MessageParser::parseStaticDataReport(staticPartB);
    require(partB && partB->partNumber == 1 && partB->shipType == 37 &&
                partB->vendorId == "VENDOR1" && partB->callSign == "CALLB24" &&
                partB->dimensionToBow == 12 && partB->dimensionToStern == 8 &&
                partB->dimensionToPort == 3 && partB->dimensionToStarboard == 4,
            "AIS message 24 part B");

    std::vector<std::uint8_t> aircraft(21, 0);
    putBits(aircraft, 0, 6, 9);
    putBits(aircraft, 8, 30, mmsi);
    putBits(aircraft, 38, 12, 1234);
    putBits(aircraft, 50, 10, 180);
    putBits(aircraft, 60, 1, 1);
    putBits(aircraft, 61, 28, static_cast<std::uint32_t>(-600000));
    putBits(aircraft, 89, 27, 3600000);
    putBits(aircraft, 116, 12, 1234);
    putBits(aircraft, 128, 6, 57);
    putBits(aircraft, 134, 1, 1);
    putBits(aircraft, 142, 1, 0);
    putBits(aircraft, 146, 1, 1);
    putBits(aircraft, 147, 1, 1);
    putBits(aircraft, 148, 1, 1);
    putBits(aircraft, 149, 19, 0x34567);
    auto aircraftReport = MessageParser::parseAircraftPositionReport(aircraft);
    require(aircraftReport && aircraftReport->altitudeMetres == 1234 &&
                aircraftReport->speedOverGroundKnots == 180 && aircraftReport->longitudeDegrees &&
                *aircraftReport->longitudeDegrees == -1.0 && aircraftReport->latitudeDegrees &&
                *aircraftReport->latitudeDegrees == 6.0 &&
                aircraftReport->courseOverGroundTenths == 1234 && aircraftReport->utcSecond == 57 &&
                aircraftReport->barometricAltitude && !aircraftReport->dteNotAvailable &&
                aircraftReport->assignedMode && aircraftReport->raim &&
                aircraftReport->itdmaCommunicationState &&
                aircraftReport->communicationState == 0x34567,
            "AIS message 9 aircraft position fields");

    std::vector<std::uint8_t> utcInquiry(9, 0);
    putBits(utcInquiry, 0, 6, 10);
    putBits(utcInquiry, 8, 30, mmsi);
    putBits(utcInquiry, 40, 30, 987654321);
    auto inquiry = MessageParser::parseUtcInquiry(utcInquiry);
    require(inquiry && inquiry->destinationMmsi == 987654321,
            "AIS message 10 UTC inquiry destination");

    std::vector<std::uint8_t> utcResponse(21, 0);
    putBits(utcResponse, 0, 6, 11);
    putBits(utcResponse, 8, 30, mmsi);
    putBits(utcResponse, 38, 14, 2026);
    putBits(utcResponse, 52, 4, 7);
    putBits(utcResponse, 56, 5, 21);
    putBits(utcResponse, 61, 5, 14);
    putBits(utcResponse, 66, 6, 35);
    putBits(utcResponse, 72, 6, 42);
    putBits(utcResponse, 78, 1, 1);
    putBits(utcResponse, 79, 28, 6300000);
    putBits(utcResponse, 107, 27, 35700000);
    putBits(utcResponse, 134, 4, 8);
    putBits(utcResponse, 138, 1, 1);
    putBits(utcResponse, 148, 1, 1);
    putBits(utcResponse, 149, 19, 0x12345);
    auto utc = MessageParser::parseUtcDateResponse(utcResponse);
    require(utc && utc->year == 2026 && utc->month == 7 && utc->day == 21 && utc->hour == 14 &&
                utc->minute == 35 && utc->second == 42 && utc->positionAccuracy &&
                utc->longitudeDegrees && *utc->longitudeDegrees == 10.5 && utc->latitudeDegrees &&
                *utc->latitudeDegrees == 59.5 && utc->positionFixType == 8 &&
                utc->transmitSatelliteMessage27 && utc->raim && utc->communicationState == 0x12345,
            "AIS messages 4/11 UTC and position fields");

    std::vector<std::uint8_t> interrogation(20, 0);
    putBits(interrogation, 0, 6, 15);
    putBits(interrogation, 8, 30, mmsi);
    putBits(interrogation, 40, 30, 111222333);
    putBits(interrogation, 70, 6, 3);
    putBits(interrogation, 76, 12, 20);
    putBits(interrogation, 90, 6, 5);
    putBits(interrogation, 96, 12, 30);
    putBits(interrogation, 110, 30, 444555666);
    putBits(interrogation, 140, 6, 18);
    putBits(interrogation, 146, 12, 40);
    auto interrogationMessage = MessageParser::parseInterrogation(interrogation, 160);
    require(interrogationMessage && interrogationMessage->stations[0] &&
                interrogationMessage->stations[1] &&
                interrogationMessage->stations[0]->destinationMmsi == 111222333 &&
                interrogationMessage->stations[0]->requests[0]->messageType == 3 &&
                interrogationMessage->stations[0]->requests[0]->slotOffset == 20 &&
                interrogationMessage->stations[0]->requests[1]->messageType == 5 &&
                interrogationMessage->stations[0]->requests[1]->slotOffset == 30 &&
                interrogationMessage->stations[1]->destinationMmsi == 444555666 &&
                interrogationMessage->stations[1]->requests[0]->messageType == 18 &&
                interrogationMessage->stations[1]->requests[0]->slotOffset == 40,
            "AIS message 15 two-station interrogation");

    std::vector<std::uint8_t> assigned(18, 0);
    putBits(assigned, 0, 6, 16);
    putBits(assigned, 8, 30, mmsi);
    putBits(assigned, 40, 30, 111222333);
    putBits(assigned, 70, 12, 100);
    putBits(assigned, 82, 10, 3);
    putBits(assigned, 92, 30, 444555666);
    putBits(assigned, 122, 12, 200);
    putBits(assigned, 134, 10, 5);
    auto assignment = MessageParser::parseAssignedModeCommand(assigned, 144);
    require(assignment && assignment->assignments[0] && assignment->assignments[1] &&
                assignment->assignments[0]->destinationMmsi == 111222333 &&
                assignment->assignments[0]->offset == 100 &&
                assignment->assignments[0]->increment == 3 &&
                assignment->assignments[1]->destinationMmsi == 444555666 &&
                assignment->assignments[1]->offset == 200 &&
                assignment->assignments[1]->increment == 5,
            "AIS message 16 two-station assigned mode command");

    std::vector<std::uint8_t> dgnss(21, 0);
    putBits(dgnss, 0, 6, 17);
    putBits(dgnss, 8, 30, mmsi);
    putBits(dgnss, 40, 18, static_cast<std::uint32_t>(-600));
    putBits(dgnss, 58, 17, 3600);
    putBits(dgnss, 80, 6, 1);
    putBits(dgnss, 86, 10, 321);
    putBits(dgnss, 96, 13, 4321);
    putBits(dgnss, 109, 3, 5);
    putBits(dgnss, 112, 5, 2);
    putBits(dgnss, 117, 3, 3);
    putBits(dgnss, 120, 24, 0xabcdef);
    putBits(dgnss, 144, 24, 0x123456);
    auto dgnssMessage = MessageParser::parseDgnssBroadcast(dgnss, 168);
    require(
        dgnssMessage && dgnssMessage->longitudeDegrees && *dgnssMessage->longitudeDegrees == -1.0 &&
            dgnssMessage->latitudeDegrees && *dgnssMessage->latitudeDegrees == 6.0 &&
            dgnssMessage->correction && dgnssMessage->correction->messageType == 1 &&
            dgnssMessage->correction->stationId == 321 &&
            dgnssMessage->correction->zCount == 4321 &&
            dgnssMessage->correction->sequenceNumber == 5 &&
            dgnssMessage->correction->health == 3 &&
            dgnssMessage->correction->dataWords == std::vector<std::uint32_t>({0xabcdef, 0x123456}),
        "AIS message 17 DGNSS header and correction words");
    require(!MessageParser::parseDgnssBroadcast(dgnss, 167),
            "AIS message 17 rejects N/length mismatch");

    std::vector<std::uint8_t> extendedClassB(39, 0);
    putBits(extendedClassB, 0, 6, 19);
    putBits(extendedClassB, 8, 30, mmsi);
    putBits(extendedClassB, 46, 10, 75);
    putBits(extendedClassB, 56, 1, 1);
    putBits(extendedClassB, 57, 28, 600000);
    putBits(extendedClassB, 85, 27, static_cast<std::uint32_t>(-1200000));
    putBits(extendedClassB, 112, 12, 1825);
    putBits(extendedClassB, 124, 9, 183);
    putBits(extendedClassB, 133, 6, 22);
    putSixBitText(extendedClassB, 143, 20, "LEGACY CLASS B");
    putBits(extendedClassB, 263, 8, 36);
    putBits(extendedClassB, 271, 9, 10);
    putBits(extendedClassB, 280, 9, 5);
    putBits(extendedClassB, 289, 6, 2);
    putBits(extendedClassB, 295, 6, 3);
    putBits(extendedClassB, 301, 4, 3);
    putBits(extendedClassB, 305, 1, 1);
    putBits(extendedClassB, 306, 1, 0);
    putBits(extendedClassB, 307, 1, 1);
    auto extended = MessageParser::parseExtendedClassBPositionReport(extendedClassB);
    require(extended && extended->speedOverGroundTenths == 75 && extended->positionAccuracy &&
                extended->longitudeDegrees && *extended->longitudeDegrees == 1.0 &&
                extended->latitudeDegrees && *extended->latitudeDegrees == -2.0 &&
                extended->courseOverGroundTenths == 1825 && extended->trueHeadingDegrees == 183 &&
                extended->utcSecond == 22 && extended->vesselName == "LEGACY CLASS B" &&
                extended->shipType == 36 && extended->dimensionToBow == 10 &&
                extended->dimensionToStern == 5 && extended->dimensionToPort == 2 &&
                extended->dimensionToStarboard == 3 && extended->positionFixType == 3 &&
                extended->raim && !extended->dteNotAvailable && extended->assignedMode,
            "AIS message 19 extended Class B fields");

    std::vector<std::uint8_t> aidToNavigation(41, 0);
    putBits(aidToNavigation, 0, 6, 21);
    putBits(aidToNavigation, 8, 30, mmsi);
    putBits(aidToNavigation, 38, 5, 24);
    putSixBitText(aidToNavigation, 43, 20, "PORT MARK ONE");
    putBits(aidToNavigation, 163, 1, 1);
    putBits(aidToNavigation, 164, 28, 600000);
    putBits(aidToNavigation, 192, 27, 1200000);
    putBits(aidToNavigation, 219, 9, 2);
    putBits(aidToNavigation, 228, 9, 2);
    putBits(aidToNavigation, 237, 6, 1);
    putBits(aidToNavigation, 243, 6, 1);
    putBits(aidToNavigation, 249, 4, 7);
    putBits(aidToNavigation, 253, 6, 15);
    putBits(aidToNavigation, 259, 1, 1);
    putBits(aidToNavigation, 260, 8, 0xa5);
    putBits(aidToNavigation, 268, 1, 1);
    putBits(aidToNavigation, 270, 1, 1);
    putSixBitText(aidToNavigation, 272, 9, "EXTENSION");
    auto aid = MessageParser::parseAidToNavigationReport(aidToNavigation, 328);
    require(aid && aid->aidType == 24 && aid->name == "PORT MARK ONE" &&
                aid->nameExtension == "EXTENSION" && aid->positionAccuracy &&
                aid->longitudeDegrees && *aid->longitudeDegrees == 1.0 && aid->latitudeDegrees &&
                *aid->latitudeDegrees == 2.0 && aid->dimensionToBow == 2 &&
                aid->dimensionToStern == 2 && aid->dimensionToPort == 1 &&
                aid->dimensionToStarboard == 1 && aid->positionFixType == 7 &&
                aid->utcSecond == 15 && aid->offPosition && aid->status == 0xa5 && aid->raim &&
                !aid->virtualAid && aid->assignedMode,
            "AIS message 21 aid-to-navigation fields and name extension");

    std::vector<std::uint8_t> channelManagement(21, 0);
    putBits(channelManagement, 0, 6, 22);
    putBits(channelManagement, 8, 30, mmsi);
    putBits(channelManagement, 40, 12, 2087);
    putBits(channelManagement, 52, 12, 2088);
    putBits(channelManagement, 64, 4, 2);
    putBits(channelManagement, 68, 1, 1);
    putBits(channelManagement, 69, 18, 7200);
    putBits(channelManagement, 87, 17, 36600);
    putBits(channelManagement, 104, 18, static_cast<std::uint32_t>(-6000));
    putBits(channelManagement, 122, 17, static_cast<std::uint32_t>(-36000));
    putBits(channelManagement, 142, 3, 4);
    auto channels = MessageParser::parseChannelManagement(channelManagement);
    require(channels && channels->channelA == 2087 && channels->channelB == 2088 &&
                channels->txRxMode == 2 && channels->lowPower && !channels->addressed &&
                channels->area.northEastLongitudeDegrees &&
                *channels->area.northEastLongitudeDegrees == 12.0 &&
                channels->area.northEastLatitudeDegrees &&
                *channels->area.northEastLatitudeDegrees == 61.0 &&
                channels->area.southWestLongitudeDegrees &&
                *channels->area.southWestLongitudeDegrees == -10.0 &&
                channels->area.southWestLatitudeDegrees &&
                *channels->area.southWestLatitudeDegrees == -60.0 &&
                channels->transitionalZoneSize == 4,
            "AIS message 22 broadcast channel management area");

    std::vector<std::uint8_t> addressedChannels(21, 0);
    putBits(addressedChannels, 0, 6, 22);
    putBits(addressedChannels, 8, 30, mmsi);
    putBits(addressedChannels, 40, 12, 2087);
    putBits(addressedChannels, 52, 12, 2088);
    putBits(addressedChannels, 69, 18, 111222333 >> 12);
    putBits(addressedChannels, 87, 17, (111222333 & 0xfff) << 5);
    putBits(addressedChannels, 104, 18, 444555666 >> 12);
    putBits(addressedChannels, 122, 17, (444555666 & 0xfff) << 5);
    putBits(addressedChannels, 139, 1, 1);
    auto addressedChannelCommand = MessageParser::parseChannelManagement(addressedChannels);
    require(addressedChannelCommand && addressedChannelCommand->addressed &&
                addressedChannelCommand->destinationMmsi[0] == 111222333 &&
                addressedChannelCommand->destinationMmsi[1] == 444555666,
            "AIS message 22 addressed station identifiers");

    std::vector<std::uint8_t> groupAssignment(20, 0);
    putBits(groupAssignment, 0, 6, 23);
    putBits(groupAssignment, 8, 30, mmsi);
    putBits(groupAssignment, 40, 18, 12000);
    putBits(groupAssignment, 58, 17, 37200);
    putBits(groupAssignment, 75, 18, 6000);
    putBits(groupAssignment, 93, 17, 36000);
    putBits(groupAssignment, 110, 4, 2);
    putBits(groupAssignment, 114, 8, 70);
    putBits(groupAssignment, 144, 2, 1);
    putBits(groupAssignment, 146, 4, 5);
    putBits(groupAssignment, 150, 4, 3);
    auto group = MessageParser::parseGroupAssignment(groupAssignment);
    require(
        group && group->area.northEastLongitudeDegrees &&
            *group->area.northEastLongitudeDegrees == 20.0 &&
            group->area.northEastLatitudeDegrees && *group->area.northEastLatitudeDegrees == 62.0 &&
            group->area.southWestLongitudeDegrees &&
            *group->area.southWestLongitudeDegrees == 10.0 &&
            group->area.southWestLatitudeDegrees && *group->area.southWestLatitudeDegrees == 60.0 &&
            group->stationType == 2 && group->shipType == 70 && group->txRxMode == 1 &&
            group->reportingInterval == 5 && group->quietTimeMinutes == 3,
        "AIS message 23 regional group assignment");

    std::vector<std::uint8_t> singleSlotBinary(14, 0);
    putBits(singleSlotBinary, 0, 6, 25);
    putBits(singleSlotBinary, 8, 30, mmsi);
    putBits(singleSlotBinary, 38, 1, 1);
    putBits(singleSlotBinary, 39, 1, 1);
    putBits(singleSlotBinary, 40, 30, 987654321);
    putBits(singleSlotBinary, 72, 10, 366);
    putBits(singleSlotBinary, 82, 6, 7);
    putBits(singleSlotBinary, 88, 17, 0x15555);
    auto binary25 = MessageParser::parseFlexibleBinaryMessage(singleSlotBinary, 105);
    require(binary25 && binary25->addressed && binary25->applicationIdentifierPresent &&
                binary25->destinationMmsi == 987654321 && binary25->designatedAreaCode == 366 &&
                binary25->functionIdentifier == 7 && binary25->dataBitCount == 17 &&
                binary25->data.size() == 3 && binary25->data[0] == 0xaa &&
                binary25->data[1] == 0xaa && binary25->data[2] == 0x80 &&
                !binary25->communicationState,
            "AIS message 25 addressed structured partial-byte data");

    std::vector<std::uint8_t> multiSlotBinary(16, 0);
    putBits(multiSlotBinary, 0, 6, 26);
    putBits(multiSlotBinary, 8, 30, mmsi);
    putBits(multiSlotBinary, 38, 1, 0);
    putBits(multiSlotBinary, 39, 1, 0);
    putBits(multiSlotBinary, 40, 32, 0xaabbccdd);
    putBits(multiSlotBinary, 72, 32, 0x12345678);
    putBits(multiSlotBinary, 104, 4, 0);
    putBits(multiSlotBinary, 108, 1, 1);
    putBits(multiSlotBinary, 109, 19, 0x54321);
    auto binary26 = MessageParser::parseFlexibleBinaryMessage(multiSlotBinary, 128);
    require(binary26 && !binary26->addressed && !binary26->applicationIdentifierPresent &&
                binary26->dataBitCount == 64 && binary26->data.size() == 8 &&
                binary26->data[0] == 0xaa && binary26->data[1] == 0xbb &&
                binary26->data[2] == 0xcc && binary26->data[3] == 0xdd &&
                binary26->data[4] == 0x12 && binary26->data[5] == 0x34 &&
                binary26->data[6] == 0x56 && binary26->data[7] == 0x78 &&
                binary26->itdmaCommunicationState && *binary26->itdmaCommunicationState &&
                binary26->communicationState == 0x54321,
            "AIS message 26 broadcast binary and communication state");

    std::vector<std::uint8_t> satellite(12, 0);
    putBits(satellite, 0, 6, 27);
    putBits(satellite, 6, 2, 3);
    putBits(satellite, 8, 30, mmsi);
    putBits(satellite, 38, 1, 1);
    putBits(satellite, 39, 1, 1);
    putBits(satellite, 40, 4, 5);
    putBits(satellite, 44, 18, static_cast<std::uint32_t>(-600));
    putBits(satellite, 62, 17, 3600);
    putBits(satellite, 79, 6, 25);
    putBits(satellite, 85, 9, 270);
    putBits(satellite, 94, 1, 1);
    auto satelliteReport = MessageParser::parseSatellitePositionReport(satellite);
    require(satelliteReport && satelliteReport->header.repeatIndicator == 3 &&
                satelliteReport->positionAccuracy && satelliteReport->raim &&
                satelliteReport->navigationalStatus == 5 && satelliteReport->longitudeDegrees &&
                *satelliteReport->longitudeDegrees == -1.0 && satelliteReport->latitudeDegrees &&
                *satelliteReport->latitudeDegrees == 6.0 &&
                satelliteReport->speedOverGroundKnots == 25 &&
                satelliteReport->courseOverGroundDegrees == 270 &&
                satelliteReport->positionLatencyOverFiveSeconds,
            "AIS message 27 satellite position report");

    std::vector<std::uint8_t> singleSlotAid(21, 0);
    putBits(singleSlotAid, 0, 6, 28);
    putBits(singleSlotAid, 8, 30, mmsi);
    putBits(singleSlotAid, 38, 6, 18);
    putBits(singleSlotAid, 44, 28, 900000);
    putBits(singleSlotAid, 72, 27, static_cast<std::uint32_t>(-300000));
    putBits(singleSlotAid, 99, 2, 2);
    putBits(singleSlotAid, 101, 3, 5);
    putBits(singleSlotAid, 104, 7, 39);
    putBits(singleSlotAid, 111, 17, 12345);
    putBits(singleSlotAid, 128, 4, 3);
    putBits(singleSlotAid, 132, 9, 270);
    putBits(singleSlotAid, 141, 11, 12);
    putBits(singleSlotAid, 152, 1, 1);
    putBits(singleSlotAid, 153, 1, 1);
    putBits(singleSlotAid, 154, 4, 6);
    putBits(singleSlotAid, 158, 8, 0x5a);
    putBits(singleSlotAid, 167, 1, 1);
    auto aid28 = MessageParser::parseSingleSlotAidToNavigationReport(singleSlotAid);
    require(aid28 && aid28->utcSecond == 18 && aid28->longitudeDegrees &&
                *aid28->longitudeDegrees == 1.5 && aid28->latitudeDegrees &&
                *aid28->latitudeDegrees == -0.5 && aid28->restrictedUse == 2 &&
                aid28->stationType == 5 && aid28->aidType == 39 &&
                aid28->marineResourceNumber == 12345 && aid28->dimensionType == 3 &&
                aid28->dimensionA == 270 && aid28->dimensionB == 12 &&
                aid28->additionalDimensionData && aid28->charted && aid28->onStationStatus == 6 &&
                aid28->status == 0x5a && aid28->authenticated,
            "AIS message 28 single-slot aid-to-navigation report");

    std::vector<std::uint8_t> asmScheduledPayload(20, 0);
    putBits(asmScheduledPayload, 0, 4, 1);
    putBits(asmScheduledPayload, 4, 1, 1);
    putBits(asmScheduledPayload, 5, 2, 2);
    putBits(asmScheduledPayload, 7, 6, 37);
    putBits(asmScheduledPayload, 13, 32, 0x12345678);
    putBits(asmScheduledPayload, 45, 11, 32);
    putBits(asmScheduledPayload, 56, 10, 366);
    putBits(asmScheduledPayload, 66, 6, 22);
    putBits(asmScheduledPayload, 72, 16, 0xa55a);
    putBits(asmScheduledPayload, 120, 4, 3);
    putBits(asmScheduledPayload, 124, 4, 7);
    putBits(asmScheduledPayload, 128, 8, 40);
    putBits(asmScheduledPayload, 136, 2, 2);
    putBits(asmScheduledPayload, 138, 8, 60);
    putBits(asmScheduledPayload, 146, 2, 1);
    putBits(asmScheduledPayload, 148, 8, 80);
    putBits(asmScheduledPayload, 156, 2, 3);
    auto scheduledAsm = AsmMessageParser::parseDataMessage(asmScheduledPayload, 160);
    require(scheduledAsm && scheduledAsm->header.messageId == 1 &&
                scheduledAsm->header.retransmit && scheduledAsm->header.repeatIndicator == 2 &&
                scheduledAsm->header.sessionId == 37 &&
                scheduledAsm->header.sourceId == 0x12345678 &&
                scheduledAsm->designatedAreaCode == 366 && scheduledAsm->functionIdentifier == 22 &&
                scheduledAsm->applicationBitCount == 16 &&
                scheduledAsm->applicationData == std::vector<std::uint8_t>({0xa5, 0x5a}) &&
                scheduledAsm->mitdma && scheduledAsm->mitdma->transmitBlockCounter == 3 &&
                scheduledAsm->mitdma->blockIdentifier == 7 &&
                scheduledAsm->mitdma->slotIncrement == std::array<std::uint8_t, 3>({40, 60, 80}) &&
                scheduledAsm->mitdma->slotCount == std::array<std::uint8_t, 3>({2, 1, 3}),
            "ASM message 1 scheduled broadcast and MITDMA state");

    std::vector<std::uint8_t> asmAck(16, 0);
    putBits(asmAck, 0, 4, 5);
    putBits(asmAck, 7, 6, 12);
    putBits(asmAck, 13, 32, 0x10203040);
    putBits(asmAck, 45, 32, 0x50607080);
    putBits(asmAck, 77, 16, 0x0125);
    putBits(asmAck, 93, 2, 2);
    putBits(asmAck, 95, 8, 197);
    auto asmAcknowledgement = AsmMessageParser::parseAcknowledgement(asmAck, 128);
    require(asmAcknowledgement && asmAcknowledgement->header.sessionId == 12 &&
                asmAcknowledgement->header.sourceId == 0x10203040 &&
                asmAcknowledgement->destinationId == 0x50607080 &&
                asmAcknowledgement->nackMask == 0x0125 &&
                asmAcknowledgement->codingRateAdaptationRequest == 2 &&
                asmAcknowledgement->channelQualityIndicator == 197,
            "ASM message 5 acknowledgement fields");

    std::vector<std::uint8_t> asmGeographic(20, 0);
    putBits(asmGeographic, 0, 4, 6);
    putBits(asmGeographic, 7, 6, 9);
    putBits(asmGeographic, 13, 32, 0x11223344);
    putBits(asmGeographic, 45, 18, 12000);
    putBits(asmGeographic, 63, 17, 37200);
    putBits(asmGeographic, 80, 18, 6000);
    putBits(asmGeographic, 98, 17, 36000);
    putBits(asmGeographic, 115, 11, 32);
    putBits(asmGeographic, 128, 10, 1);
    putBits(asmGeographic, 138, 6, 31);
    putBits(asmGeographic, 144, 16, 0xbeef);
    auto geographicAsm = AsmMessageParser::parseDataMessage(asmGeographic, 160);
    require(geographicAsm && geographicAsm->geographicArea &&
                geographicAsm->geographicArea->northEastLongitudeDegrees == 20.0 &&
                geographicAsm->geographicArea->northEastLatitudeDegrees == 62.0 &&
                geographicAsm->geographicArea->southWestLongitudeDegrees == 10.0 &&
                geographicAsm->geographicArea->southWestLatitudeDegrees == 60.0 &&
                geographicAsm->designatedAreaCode == 1 && geographicAsm->functionIdentifier == 31 &&
                geographicAsm->applicationData == std::vector<std::uint8_t>({0xbe, 0xef}),
            "ASM message 6 geographical multicast");

    std::vector<std::uint8_t> asmManagement(32, 0);
    putBits(asmManagement, 0, 4, 7);
    putBits(asmManagement, 7, 6, 21);
    putBits(asmManagement, 13, 32, 0x13572468);
    for (std::size_t i = 0; i < 8; ++i)
        putBits(asmManagement, 45 + i * 26, 2, 3);
    putBits(asmManagement, 45, 2, 0);
    putBits(asmManagement, 47, 12, 2047);
    putBits(asmManagement, 59, 4, 5);
    putBits(asmManagement, 63, 4, 9);
    putBits(asmManagement, 67, 4, 8);
    const auto lastReservation = 45 + 7 * 26;
    putBits(asmManagement, lastReservation, 2, 2);
    putBits(asmManagement, lastReservation + 2, 12, 4095);
    putBits(asmManagement, lastReservation + 14, 4, 15);
    putBits(asmManagement, lastReservation + 18, 4, 15);
    putBits(asmManagement, lastReservation + 22, 4, 13);
    auto asmLinkManagement = AsmMessageParser::parseDataLinkManagement(asmManagement, 256);
    require(asmLinkManagement && asmLinkManagement->header.sessionId == 21 &&
                asmLinkManagement->reservations[0] &&
                asmLinkManagement->reservations[0]->channelSelection == 0 &&
                asmLinkManagement->reservations[0]->offset == 2047 &&
                asmLinkManagement->reservations[0]->slotCount == 5 &&
                asmLinkManagement->reservations[0]->timeoutMinutes == 9 &&
                asmLinkManagement->reservations[0]->incrementSlots == 225 &&
                !asmLinkManagement->reservations[1] && asmLinkManagement->reservations[7] &&
                asmLinkManagement->reservations[7]->channelSelection == 2 &&
                asmLinkManagement->reservations[7]->offset == 4095 &&
                asmLinkManagement->reservations[7]->slotCount == 15 &&
                asmLinkManagement->reservations[7]->timeoutMinutes == 15 &&
                asmLinkManagement->reservations[7]->incrementSlots == 1125,
            "ASM message 7 data-link reservations");

    require(LinkIdCodec::encode(0) == 0xc2e28e4fU && LinkIdCodec::encode(1) == 0xc6e2f1b0U,
            "M.2092 Link ID official codewords");
    for (std::uint8_t id = 0; id < 64; ++id)
    {
        auto exact = LinkIdCodec::decode(LinkIdCodec::encode(id));
        auto corrected = LinkIdCodec::decode(LinkIdCodec::encode(id) ^ 0x0000007fU);
        require(exact && exact->linkId == id && exact->correctedBits == 0 && corrected &&
                    corrected->linkId == id && corrected->correctedBits == 7,
                "M.2092 Link ID decode and seven-bit correction");
    }
    const auto nearestDifference = LinkIdCodec::encode(0) ^ LinkIdCodec::encode(1);
    std::uint32_t halfwayMask = 0;
    for (std::uint8_t bit = 0, selected = 0; bit < 32 && selected < 8; ++bit)
        if ((nearestDifference >> bit) & 1U)
        {
            halfwayMask |= std::uint32_t(1) << bit;
            ++selected;
        }
    require(!LinkIdCodec::decode(LinkIdCodec::encode(0) ^ halfwayMask),
            "M.2092 Link ID rejects ambiguous eight-bit corruption");

    VdeTerBulletinPayload bulletinPayload;
    bulletinPayload.startTimeSecondsSince2000 = 0x10203040;
    bulletinPayload.validityMinutes = 65535;
    bulletinPayload.tdmaFrameSizeHexslots = 15;
    bulletinPayload.serviceArea = {20.0, 62.0, -10.0, -60.0, 1};
    std::iota(bulletinPayload.certificateFingerprint.begin(),
              bulletinPayload.certificateFingerprint.end(), 1);
    std::iota(bulletinPayload.authenticationSequence.begin(),
              bulletinPayload.authenticationSequence.end(), 0x40);
    VdeTerPhysicalChannel physical0;
    physical0.number = 0;
    physical0.frequencyChannel = 1284;
    physical0.bandwidth = 2;
    physical0.mobileTransmit = true;
    physical0.randomAccessSelectionInterval = 511;
    physical0.shortDataMessageLimit = 127;
    physical0.tdmaChannels[0] = {{1, true, 15}, {3, false, 14}};
    physical0.tdmaChannels[5] = {{4, true, 1}};
    VdeTerPhysicalChannel physical1;
    physical1.number = 1;
    physical1.frequencyChannel = 2284;
    physical1.bandwidth = 0;
    physical1.tdmaChannels[2] = {{2, false, 7}, {5, true, 8}};
    bulletinPayload.physicalChannels = {physical0, physical1};
    auto encodedBulletin = VdeTerBulletinCodec::encode(bulletinPayload);
    auto decodedBulletinPayload =
        encodedBulletin ? VdeTerBulletinCodec::decode(*encodedBulletin) : std::nullopt;
    require(decodedBulletinPayload &&
                decodedBulletinPayload->startTimeSecondsSince2000 == 0x10203040 &&
                decodedBulletinPayload->validityMinutes == 65535 &&
                decodedBulletinPayload->physicalChannels.size() == 2 &&
                decodedBulletinPayload->physicalChannels[0].frequencyChannel == 1284 &&
                decodedBulletinPayload->physicalChannels[0].tdmaChannels[0].size() == 2 &&
                decodedBulletinPayload->physicalChannels[0].tdmaChannels[5][0].function == 4 &&
                decodedBulletinPayload->physicalChannels[1].tdmaChannels[2][1].repeat &&
                decodedBulletinPayload->serviceArea.northEastLongitudeDegrees == 20.0 &&
                decodedBulletinPayload->serviceArea.southWestLatitudeDegrees == -60.0 &&
                decodedBulletinPayload->certificateFingerprint ==
                    bulletinPayload.certificateFingerprint &&
                decodedBulletinPayload->authenticationSequence ==
                    bulletinPayload.authenticationSequence,
            "VDE-TER bulletin physical/logical channels and authentication fields");

    VdeTerBulletinPayload runtimeBulletin = bulletinPayload;
    runtimeBulletin.physicalChannels.resize(1);
    auto& runtimePhysical = runtimeBulletin.physicalChannels[0];
    runtimePhysical.tdmaChannels = {};
    for (auto& tdma : runtimePhysical.tdmaChannels)
        tdma = {{1, false, 2}, {3, false, 13}};
    auto encodedRuntimeBulletin = VdeTerBulletinCodec::encode(runtimeBulletin);
    TestBulletinAuthenticator rejectAuthenticator(false);
    TestBulletinAuthenticator acceptAuthenticator(true);
    require(encodedRuntimeBulletin && !VdeTerBulletinCodec::authenticatedRuntimeConfiguration(
                                          *encodedRuntimeBulletin, rejectAuthenticator),
            "unverified VDE-TER bulletin cannot become runtime configuration");
    auto runtimeConfiguration = VdeTerBulletinCodec::authenticatedRuntimeConfiguration(
        *encodedRuntimeBulletin, acceptAuthenticator);
    require(runtimeConfiguration && runtimeConfiguration->frequencyChannel == 1284 &&
                runtimeConfiguration->randomAccessSlots[4].test(0) &&
                runtimeConfiguration->randomAccessSlots[4].test(1) &&
                runtimeConfiguration->dataSlots[4].test(2) &&
                runtimeConfiguration->dataSlots[4].test(14) &&
                runtimeConfiguration->dataSlots[4].test(17),
            "authenticated bulletin expands repeating runtime slot map");
    VdeTerPkiAuthenticator missingCertificate(
        [](const std::array<std::uint8_t, 6>&) -> std::optional<VdeTerPkiAuthenticator::Certificate>
        { return std::nullopt; }, [](const auto&, const auto&, const auto&) { return true; });
    require(!VdeTerBulletinCodec::authenticatedRuntimeConfiguration(*encodedRuntimeBulletin,
                                                                    missingCertificate),
            "PKI adapter rejects unknown certificate fingerprint");
    VdeTerPkiAuthenticator validCertificate(
        [](const std::array<std::uint8_t, 6>& fingerprint)
            -> std::optional<VdeTerPkiAuthenticator::Certificate>
        {
            return fingerprint[0] == 1
                       ? std::optional<VdeTerPkiAuthenticator::Certificate>({0x30, 0x01})
                       : std::nullopt;
        },
        [](const auto& certificate, const auto& authenticatedBytes, const auto& signature)
        { return certificate.size() == 2 && !authenticatedBytes.empty() && signature[0] == 0x40; });
    require(VdeTerBulletinCodec::authenticatedRuntimeConfiguration(*encodedRuntimeBulletin,
                                                                   validCertificate)
                .has_value(),
            "PKI adapter delegates certificate-backed signature verification");

    VdeTerBulletinStore bulletinStore;
    runtimeBulletin.startTimeSecondsSince2000 = 100;
    runtimeBulletin.validityMinutes = 10;
    runtimeBulletin.serviceArea.priority = 2;
    auto storedA = VdeTerBulletinCodec::encode(runtimeBulletin);
    runtimeBulletin.startTimeSecondsSince2000 = 200;
    runtimeBulletin.serviceArea.priority = 1;
    auto storedB = VdeTerBulletinCodec::encode(runtimeBulletin);
    runtimeBulletin.startTimeSecondsSince2000 = 1000;
    runtimeBulletin.serviceArea.priority = 0;
    auto storedFuture = VdeTerBulletinCodec::encode(runtimeBulletin);
    require(storedA && storedB && storedFuture &&
                bulletinStore.install(1001, 1, 1, *storedA, acceptAuthenticator) &&
                bulletinStore.install(1002, 2, 2, *storedB, acceptAuthenticator) &&
                bulletinStore.install(1003, 3, 3, *storedFuture, acceptAuthenticator) &&
                bulletinStore.size() == 3,
            "authenticated bulletin versions installed");
    auto beforeActivation = bulletinStore.select(50);
    auto firstActive = bulletinStore.select(150);
    auto higherPriority = bulletinStore.select(250);
    auto futureActive = bulletinStore.select(1001);
    auto allExpired = bulletinStore.select(1600);
    require(!beforeActivation && firstActive && firstActive->version == 1 && higherPriority &&
                higherPriority->version == 2 && futureActive && futureActive->version == 3 &&
                !allExpired && bulletinStore.size() == 0,
            "bulletin store activation priority version and expiry selection");
    NetworkScheduler configuredNetwork;
    configuredNetwork.applyVdeConfiguration(*runtimeConfiguration);
    DdsFrame configuredRequest;
    configuredRequest.family = "VDE";
    configuredRequest.slot = 0;
    configuredRequest.slotCount = 1;
    auto configuredNetworkFrame = configuredNetwork.schedule(configuredRequest);
    require(configuredNetworkFrame && configuredNetworkFrame->slot >= 2 &&
                configuredNetworkFrame->slot % 15 >= 2,
            "network scheduler obeys bulletin data slots");
    SlotTable configuredSlots;
    configuredSlots.applyVdeConfiguration(*runtimeConfiguration);
    auto configuredCandidates = configuredSlots.candidates(4, 0, 15, 1);
    require(configuredCandidates.size() == 13 && configuredCandidates.front() == 2,
            "LME candidates obey bulletin data slots");
    AccessScheduler configuredAccess;
    configuredAccess.applyVdeConfiguration(*runtimeConfiguration);
    configuredRequest.channel = 4;
    configuredRequest.accessScheme = "SOTDMA";
    auto configuredDataSlot = configuredAccess.select(configuredRequest);
    configuredRequest.accessScheme = "RATDMA";
    configuredRequest.sequence = 2;
    auto configuredRandomSlot = configuredAccess.select(configuredRequest);
    require(configuredDataSlot && *configuredDataSlot % 15 >= 2 && configuredRandomSlot &&
                *configuredRandomSlot % 15 < 2,
            "MAC scheduler separates bulletin data and random-access slots");
    auto invalidBulletin = *encodedBulletin;
    invalidBulletin[10] |= 0x08;
    require(!VdeTerBulletinCodec::decode(invalidBulletin),
            "VDE-TER bulletin reserved physical-channel bit rejected");
    bulletinPayload.serviceArea.northEastLongitudeDegrees = 181.0;
    require(!VdeTerBulletinCodec::encode(bulletinPayload),
            "VDE-TER bulletin invalid service-area coordinate rejected");

    VdeTerMessage bulletinStart;
    bulletinStart.type = VdeTerMessageType::BulletinStart;
    bulletinStart.sourceId = 0x11223344;
    bulletinStart.controlStationId = 7;
    bulletinStart.serviceCapability = 2;
    bulletinStart.bulletinBoardVersion = 1234;
    bulletinStart.fragmentCount = 3;
    const auto firstBoundary = encodedBulletin->size() / 3;
    const auto secondBoundary = encodedBulletin->size() * 2 / 3;
    bulletinStart.payload.assign(encodedBulletin->begin(),
                                 encodedBulletin->begin() + firstBoundary);
    VdeTerMessage bulletinMiddle = bulletinStart;
    bulletinMiddle.type = VdeTerMessageType::BulletinContinuation;
    bulletinMiddle.fragmentNumber = 2;
    bulletinMiddle.payload.assign(encodedBulletin->begin() + firstBoundary,
                                  encodedBulletin->begin() + secondBoundary);
    VdeTerMessage bulletinFinish = bulletinStart;
    bulletinFinish.type = VdeTerMessageType::BulletinEnd;
    bulletinFinish.fragmentNumber = 3;
    bulletinFinish.payload.assign(encodedBulletin->begin() + secondBoundary,
                                  encodedBulletin->end());
    VdeTerBulletinAssembler bulletinAssembler;
    require(!bulletinAssembler.accept(bulletinStart) && !bulletinAssembler.accept(bulletinMiddle),
            "VDE-TER bulletin assembler waits for all fragments");
    auto assembledBulletin = bulletinAssembler.accept(bulletinFinish);
    require(assembledBulletin && *assembledBulletin == *encodedBulletin &&
                VdeTerBulletinCodec::decode(*assembledBulletin),
            "VDE-TER bulletin messages 20/21/22 reassemble full payload");
    bulletinAssembler.accept(bulletinStart);
    bulletinFinish.fragmentNumber = 2;
    require(!bulletinAssembler.accept(bulletinFinish) && !bulletinAssembler.accept(bulletinMiddle),
            "VDE-TER bulletin wrong fragment type resets assembly");

    auto vdeRoundTrip = [](const VdeTerMessage& message)
    {
        auto encoded = VdeTerMessageCodec::encode(message);
        return encoded ? VdeTerMessageCodec::decode(*encoded) : std::nullopt;
    };
    VdeTerMessage vdeMac;
    vdeMac.type = VdeTerMessageType::MediaAccessControl;
    vdeMac.sourceId = 0x10203040;
    vdeMac.randomAccessSelectionInterval = 511;
    vdeMac.shortDataMessageLimit = 127;
    vdeMac.systemStatus = 10;
    auto decodedVdeMac = vdeRoundTrip(vdeMac);
    require(decodedVdeMac && decodedVdeMac->sourceId == 0x10203040 &&
                decodedVdeMac->randomAccessSelectionInterval == 511 &&
                decodedVdeMac->shortDataMessageLimit == 127 && decodedVdeMac->systemStatus == 10,
            "VDE-TER message 0 media access control");

    VdeTerMessage allocation;
    allocation.type = VdeTerMessageType::ResourceAllocation;
    allocation.sourceId = 0x11111111;
    allocation.destinationId = 0x22222222;
    allocation.logicalChannelTx = 8;
    allocation.logicalChannelRx = 9;
    allocation.linkId = 19;
    allocation.tdmaFrameDelay = 3;
    allocation.channelQualityIndicator = 201;
    auto decodedAllocation = vdeRoundTrip(allocation);
    require(decodedAllocation && decodedAllocation->logicalChannelTx == 8 &&
                decodedAllocation->logicalChannelRx == 9 && decodedAllocation->linkId == 19 &&
                decodedAllocation->tdmaFrameDelay == 3 &&
                decodedAllocation->channelQualityIndicator == 201,
            "VDE-TER message 4 resource allocation");

    VdeTerMessage vdeAck;
    vdeAck.type = VdeTerMessageType::Acknowledgement;
    vdeAck.sourceId = 0x22222222;
    vdeAck.destinationId = 0x11111111;
    vdeAck.acknowledgementMasks = {0x0001, 0x8000, 0x0102};
    vdeAck.channelQualityIndicator = 180;
    vdeAck.adaptiveCodingOrEndDelivery = 3;
    vdeAck.powerSetting = 2;
    auto decodedVdeAck = vdeRoundTrip(vdeAck);
    require(decodedVdeAck && decodedVdeAck->acknowledgementMasks == vdeAck.acknowledgementMasks &&
                decodedVdeAck->adaptiveCodingOrEndDelivery == 3 && decodedVdeAck->powerSetting == 2,
            "VDE-TER message 13 acknowledgement");

    VdeTerMessage vdeRequest;
    vdeRequest.type = VdeTerMessageType::ResourceRequest;
    vdeRequest.originalSourceId = 1;
    vdeRequest.nodeSourceId = 2;
    vdeRequest.nodeDestinationId = 3;
    vdeRequest.originalDestinationId = 4;
    vdeRequest.terminalCapabilities = 0x12;
    auto decodedRequest = vdeRoundTrip(vdeRequest);
    require(decodedRequest && decodedRequest->originalSourceId == 1 &&
                decodedRequest->nodeSourceId == 2 && decodedRequest->nodeDestinationId == 3 &&
                decodedRequest->originalDestinationId == 4 &&
                decodedRequest->terminalCapabilities == 0x12,
            "VDE-TER message 90 resource request and M.2092-2 capabilities");

    VdeTerMessage shortData;
    shortData.type = VdeTerMessageType::ShortDataAcknowledged;
    shortData.sourceId = 0x01020304;
    shortData.destinationId = 0x05060708;
    shortData.retransmissionNumber = 7;
    shortData.payload = {0xde, 0xad, 0xbe, 0xef};
    auto decodedShortData = vdeRoundTrip(shortData);
    require(decodedShortData && decodedShortData->destinationId == 0x05060708 &&
                decodedShortData->retransmissionNumber == 7 &&
                decodedShortData->payload == shortData.payload,
            "VDE-TER message 92 acknowledged short data");
    shortData.type = VdeTerMessageType::ShortDataUnacknowledged;
    shortData.destinationId = 0;
    auto decodedBroadcast = vdeRoundTrip(shortData);
    require(decodedBroadcast && decodedBroadcast->destinationId == 0 &&
                decodedBroadcast->payload == shortData.payload,
            "VDE-TER message 93 broadcast short data");

    VdeTerMessage bulletin;
    bulletin.type = VdeTerMessageType::BulletinStart;
    bulletin.sourceId = 0xaabbccdd;
    bulletin.controlStationId = 9;
    bulletin.serviceCapability = 2;
    bulletin.bulletinBoardVersion = 1234;
    bulletin.fragmentCount = 3;
    bulletin.payload = {1, 2, 3};
    auto decodedBulletin = vdeRoundTrip(bulletin);
    require(decodedBulletin && decodedBulletin->serviceCapability == 2 &&
                decodedBulletin->bulletinBoardVersion == 1234 &&
                decodedBulletin->fragmentCount == 3 && decodedBulletin->payload == bulletin.payload,
            "VDE-TER messages 20 bulletin start");
    bulletin.type = VdeTerMessageType::BulletinContinuation;
    bulletin.fragmentNumber = 2;
    auto decodedBulletinContinuation = vdeRoundTrip(bulletin);
    bulletin.type = VdeTerMessageType::BulletinEnd;
    bulletin.fragmentNumber = 3;
    auto decodedBulletinEnd = vdeRoundTrip(bulletin);
    require(decodedBulletinContinuation && decodedBulletinContinuation->fragmentNumber == 2 &&
                decodedBulletinEnd && decodedBulletinEnd->fragmentNumber == 3,
            "VDE-TER messages 21/22 bulletin continuation and end");

    VdeTerMessage fragment;
    fragment.type = VdeTerMessageType::StartFragment;
    fragment.sourceId = 0x11112222;
    fragment.destinationId = 0x33334444;
    fragment.fragmentCount = 3;
    fragment.fragmentNumber = 250;
    fragment.continueResourceUsage = true;
    fragment.payload = {9, 8, 7};
    auto decodedStart = vdeRoundTrip(fragment);
    fragment.type = VdeTerMessageType::ContinuationFragment;
    fragment.fragmentNumberInFrame = 2;
    auto decodedContinuation = vdeRoundTrip(fragment);
    fragment.type = VdeTerMessageType::EndFragment;
    fragment.fragmentNumber = 252;
    fragment.continueResourceUsage = false;
    auto decodedEnd = vdeRoundTrip(fragment);
    require(decodedStart && decodedStart->continueResourceUsage && decodedContinuation &&
                decodedContinuation->fragmentNumberInFrame == 2 && decodedEnd &&
                !decodedEnd->continueResourceUsage && decodedEnd->fragmentNumber == 252,
            "VDE-TER messages 74/75/76 data fragments");

    auto encodedMac = VdeTerMessageCodec::encode(vdeMac);
    VdeTerMessage padding;
    auto encodedPadding = VdeTerMessageCodec::encode(padding);
    auto encodedShort = VdeTerMessageCodec::encode(shortData);
    std::vector<std::uint8_t> vdePacket;
    vdePacket.insert(vdePacket.end(), encodedMac->begin(), encodedMac->end());
    vdePacket.insert(vdePacket.end(), encodedPadding->begin(), encodedPadding->end());
    vdePacket.insert(vdePacket.end(), encodedShort->begin(), encodedShort->end());
    auto decodedPacket = VdeTerMessageCodec::decodePacket(vdePacket);
    require(decodedPacket && decodedPacket->size() == 3 &&
                (*decodedPacket)[1].type == VdeTerMessageType::Padding,
            "VDE-TER multiple messages and padding in one packet");
    vdePacket[2] = 0;
    require(!VdeTerMessageCodec::decodePacket(vdePacket),
            "VDE-TER invalid embedded message length rejected");

    VdeTerMessage sessionStart;
    sessionStart.type = VdeTerMessageType::StartFragment;
    sessionStart.sourceId = 0x11112222;
    sessionStart.destinationId = 0x33334444;
    sessionStart.sessionId = 0;
    sessionStart.fragmentCount = 3;
    sessionStart.fragmentNumber = 254;
    sessionStart.continueResourceUsage = true;
    sessionStart.payload = {1, 2};
    VdeTerMessage sessionMiddle = sessionStart;
    sessionMiddle.type = VdeTerMessageType::ContinuationFragment;
    sessionMiddle.fragmentNumberInFrame = 2;
    sessionMiddle.fragmentNumber = 255;
    sessionMiddle.payload = {3, 4};
    VdeTerMessage sessionEnd = sessionStart;
    sessionEnd.type = VdeTerMessageType::EndFragment;
    sessionEnd.fragmentNumber = 0;
    sessionEnd.continueResourceUsage = false;
    sessionEnd.payload = {5, 6};
    VdeTerSessionManager receiveSession;
    auto acceptedStart = receiveSession.accept(sessionStart, 100);
    auto acceptedEnd = receiveSession.accept(sessionEnd, 100);
    auto missingAck = receiveSession.acknowledgement(0x11112222, 0x33334444, 0, 100, 190);
    require(acceptedStart.accepted && acceptedEnd.accepted && !acceptedEnd.completedPayload &&
                missingAck && missingAck->acknowledgementMasks[0] == 0 &&
                missingAck->acknowledgementMasks[1] == 0 &&
                missingAck->acknowledgementMasks[2] == 0x0002 &&
                missingAck->channelQualityIndicator == 190,
            "VDE-TER message 13 latest-three-frame NACK mask");
    VdeTerSessionManager transmitSession;
    require(transmitSession.trackTransmission(100, {sessionStart, sessionMiddle, sessionEnd}),
            "VDE-TER transmit frame tracked");
    auto retransmit = transmitSession.applyAcknowledgement(100, *missingAck);
    require(retransmit.size() == 1 && retransmit[0].fragmentNumber == 255,
            "VDE-TER NACK retransmits only missing fragment");
    auto acceptedMiddle = receiveSession.accept(sessionMiddle, 100);
    auto duplicateMiddle = receiveSession.accept(sessionMiddle, 100);
    auto completeAck = receiveSession.acknowledgement(0x11112222, 0x33334444, 0, 100);
    require(acceptedMiddle.accepted && acceptedMiddle.completedPayload &&
                *acceptedMiddle.completedPayload == std::vector<std::uint8_t>({1, 2, 3, 4, 5, 6}) &&
                duplicateMiddle.accepted && duplicateMiddle.duplicate && completeAck &&
                completeAck->acknowledgementMasks[2] == 0,
            "VDE-TER wrapped fragment number reassembly duplicate and ACK");
    require(transmitSession.applyAcknowledgement(100, *completeAck).empty(),
            "VDE-TER fully acknowledged frame requires no retransmission");

    VdeTerMessage resourceRequest;
    resourceRequest.type = VdeTerMessageType::ResourceRequest;
    resourceRequest.originalSourceId = 0x01010101;
    resourceRequest.nodeSourceId = 0x01010101;
    resourceRequest.nodeDestinationId = 0x02020202;
    resourceRequest.originalDestinationId = 0x02020202;
    resourceRequest.terminalCapabilities = 2;
    VdeTerResourceController retryController({2, 5, 2});
    require(retryController.begin(resourceRequest, 10) && retryController.advance(11).empty(),
            "VDE-TER resource request begins with frame deadline");
    auto firstRetry = retryController.advance(12);
    auto secondRetry = retryController.advance(14);
    auto exhaustedRetry = retryController.advance(16);
    require(firstRetry.size() == 1 && secondRetry.size() == 1 && exhaustedRetry.empty() &&
                retryController.status().state == VdeTerResourceState::Failed &&
                retryController.status().retries == 2,
            "VDE-TER resource request retry exhaustion");

    VdeTerMessage resourceAllocation;
    resourceAllocation.type = VdeTerMessageType::ResourceAllocation;
    resourceAllocation.sourceId = 0x02020202;
    resourceAllocation.destinationId = 0x01010101;
    resourceAllocation.logicalChannelTx = 10;
    resourceAllocation.logicalChannelRx = 11;
    resourceAllocation.linkId = 19;
    resourceAllocation.tdmaFrameDelay = 2;
    resourceAllocation.sessionId = 0;
    VdeTerResourceController activeController({2, 5, 2});
    require(activeController.begin(resourceRequest, 20) &&
                activeController.acceptAllocation(resourceAllocation, 20) &&
                activeController.status().state == VdeTerResourceState::Allocated &&
                activeController.status().usableFromFrame == 22 &&
                activeController.advance(21).empty() &&
                activeController.status().state == VdeTerResourceState::Allocated,
            "VDE-TER allocation observes TDMA frame delay");
    activeController.advance(22);
    require(activeController.status().state == VdeTerResourceState::Active &&
                activeController.noteActivity(23),
            "VDE-TER allocation activates and activity refreshes timeout");
    VdeTerMessage endDelivery = vdeAck;
    endDelivery.sessionId = 0;
    endDelivery.adaptiveCodingOrEndDelivery = 3;
    require(activeController.acceptAcknowledgement(endDelivery, 24) &&
                activeController.status().state == VdeTerResourceState::Delivered,
            "VDE-TER end delivery notification completes resource session");

    VdeTerResourceController releaseController;
    require(releaseController.begin(resourceRequest, 1), "VDE-TER release session begins");
    resourceAllocation.logicalChannelTx = 255;
    resourceAllocation.logicalChannelRx = 255;
    require(releaseController.acceptAllocation(resourceAllocation, 2) &&
                releaseController.status().state == VdeTerResourceState::Released,
            "VDE-TER no-resource allocation releases session");

    auto sentence = Iec61162Codec::encodeAivdm(aisHeader);
    auto text = Iec61162Codec::encode(sentence);
    auto parsed = Iec61162Codec::parse(text);
    require(parsed.has_value(), "IEC61162 checksum parse");
    auto decoded = Iec61162Codec::decodeAivdm(*parsed);
    require(decoded && *decoded == aisHeader, "AIVDM six-bit round trip");
    std::vector<std::uint8_t> multipartPayload(200);
    std::iota(multipartPayload.begin(), multipartPayload.end(), 0);
    auto fragments = Iec61162Codec::encodeAivdmFragments(multipartPayload, 60, "3");
    require(fragments.size() > 1, "AIVDM multipart encoding");
    AivdmAssembler assembler;
    std::optional<std::vector<std::uint8_t>> multipartDecoded;
    for (auto it = fragments.rbegin(); it != fragments.rend(); ++it)
    {
        auto candidate = assembler.accept(*it);
        if (candidate)
            multipartDecoded = std::move(candidate);
    }
    require(multipartDecoded && *multipartDecoded == multipartPayload,
            "AIVDM out-of-order multipart assembly");
    text[text.size() - 4] ^= 1;
    require(!Iec61162Codec::parse(text), "IEC61162 checksum detects corruption");
    std::cout << "VDES_PROTOCOL_CORE_TESTS_PASS" << std::endl;
    return 0;
}
