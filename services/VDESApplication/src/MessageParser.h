#pragma once
#include "VDES/DdsFrame.h"
#include <array>
#include <optional>

namespace JNVDES100A::VDES
{
struct AisHeader
{
    std::uint8_t messageType = 0;
    std::uint8_t repeatIndicator = 0;
    std::uint32_t mmsi = 0;
};

struct AisPositionReport
{
    AisHeader header;
    std::uint8_t navigationalStatus = 15;
    std::int8_t rateOfTurn = -128;
    std::uint16_t speedOverGroundTenths = 1023;
    bool positionAccuracy = false;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint16_t courseOverGroundTenths = 3600;
    std::uint16_t trueHeadingDegrees = 511;
    std::uint8_t utcSecond = 60;
    bool raim = false;
    std::uint32_t communicationState = 0;
};

struct AisClassBPositionReport
{
    AisHeader header;
    std::uint16_t speedOverGroundTenths = 1023;
    bool positionAccuracy = false;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint16_t courseOverGroundTenths = 3600;
    std::uint16_t trueHeadingDegrees = 511;
    std::uint8_t utcSecond = 60;
    bool csUnit = false;
    bool displayAvailable = false;
    bool dscAvailable = false;
    bool wholeBand = false;
    bool message22Management = false;
    bool assignedMode = false;
    bool raim = false;
    bool itdmaCommunicationState = false;
    std::uint32_t communicationState = 0;
};

struct AisReservationBlock
{
    std::uint16_t offset = 0;
    std::uint8_t slotCount = 0;
    std::uint8_t timeoutMinutes = 0;
    std::uint16_t increment = 0;
};

struct AisDataLinkManagement
{
    AisHeader header;
    std::array<std::optional<AisReservationBlock>, 4> reservations;
};

struct AisStaticVoyageData
{
    AisHeader header;
    std::uint8_t aisVersion = 0;
    std::uint32_t imoNumber = 0;
    std::string callSign;
    std::string vesselName;
    std::uint8_t shipType = 0;
    std::uint16_t dimensionToBow = 0;
    std::uint16_t dimensionToStern = 0;
    std::uint8_t dimensionToPort = 0;
    std::uint8_t dimensionToStarboard = 0;
    std::uint8_t positionFixType = 0;
    std::uint8_t etaMonth = 0;
    std::uint8_t etaDay = 0;
    std::uint8_t etaHour = 24;
    std::uint8_t etaMinute = 60;
    std::uint8_t draughtTenthsMetre = 0;
    std::string destination;
    bool dteNotAvailable = true;
};

struct AisBinaryMessage
{
    AisHeader header;
    std::uint8_t sequenceNumber = 0;
    std::optional<std::uint32_t> destinationMmsi;
    bool retransmit = false;
    std::uint16_t designatedAreaCode = 0;
    std::uint8_t functionIdentifier = 0;
    std::vector<std::uint8_t> applicationData;
    std::size_t applicationBitCount = 0;
};

struct AisAcknowledgementUnit
{
    std::uint32_t destinationMmsi = 0;
    std::uint8_t sequenceNumber = 0;
};

struct AisAcknowledgement
{
    AisHeader header;
    std::array<std::optional<AisAcknowledgementUnit>, 4> acknowledgements;
};

struct AisSafetyText
{
    AisHeader header;
    std::uint8_t sequenceNumber = 0;
    std::optional<std::uint32_t> destinationMmsi;
    bool retransmit = false;
    std::string text;
};

struct AisStaticDataReport
{
    AisHeader header;
    std::uint8_t partNumber = 0;
    std::string vesselName;
    std::uint8_t shipType = 0;
    std::string vendorId;
    std::string callSign;
    std::uint16_t dimensionToBow = 0;
    std::uint16_t dimensionToStern = 0;
    std::uint8_t dimensionToPort = 0;
    std::uint8_t dimensionToStarboard = 0;
};

struct AisAircraftPositionReport
{
    AisHeader header;
    std::uint16_t altitudeMetres = 4095;
    std::uint16_t speedOverGroundKnots = 1023;
    bool positionAccuracy = false;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint16_t courseOverGroundTenths = 3600;
    std::uint8_t utcSecond = 60;
    bool barometricAltitude = false;
    bool dteNotAvailable = true;
    bool assignedMode = false;
    bool raim = false;
    bool itdmaCommunicationState = false;
    std::uint32_t communicationState = 0;
};

struct AisUtcInquiry
{
    AisHeader header;
    std::uint32_t destinationMmsi = 0;
};

struct AisUtcDateResponse
{
    AisHeader header;
    std::uint16_t year = 0;
    std::uint8_t month = 0;
    std::uint8_t day = 0;
    std::uint8_t hour = 24;
    std::uint8_t minute = 60;
    std::uint8_t second = 60;
    bool positionAccuracy = false;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint8_t positionFixType = 0;
    bool transmitSatelliteMessage27 = false;
    bool raim = false;
    std::uint32_t communicationState = 0;
};

struct AisInterrogationRequest
{
    std::uint8_t messageType = 0;
    std::uint16_t slotOffset = 0;
};

struct AisInterrogatedStation
{
    std::uint32_t destinationMmsi = 0;
    std::array<std::optional<AisInterrogationRequest>, 2> requests;
};

struct AisInterrogation
{
    AisHeader header;
    std::array<std::optional<AisInterrogatedStation>, 2> stations;
};

struct AisAssignedModeEntry
{
    std::uint32_t destinationMmsi = 0;
    std::uint16_t offset = 0;
    std::uint16_t increment = 0;
};

struct AisAssignedModeCommand
{
    AisHeader header;
    std::array<std::optional<AisAssignedModeEntry>, 2> assignments;
};

struct AisDgnssCorrection
{
    std::uint8_t messageType = 0;
    std::uint16_t stationId = 0;
    std::uint16_t zCount = 0;
    std::uint8_t sequenceNumber = 0;
    std::uint8_t health = 0;
    std::vector<std::uint32_t> dataWords;
};

struct AisDgnssBroadcast
{
    AisHeader header;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::optional<AisDgnssCorrection> correction;
};

struct AisExtendedClassBPositionReport
{
    AisHeader header;
    std::uint16_t speedOverGroundTenths = 1023;
    bool positionAccuracy = false;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint16_t courseOverGroundTenths = 3600;
    std::uint16_t trueHeadingDegrees = 511;
    std::uint8_t utcSecond = 60;
    std::string vesselName;
    std::uint8_t shipType = 0;
    std::uint16_t dimensionToBow = 0;
    std::uint16_t dimensionToStern = 0;
    std::uint8_t dimensionToPort = 0;
    std::uint8_t dimensionToStarboard = 0;
    std::uint8_t positionFixType = 0;
    bool raim = false;
    bool dteNotAvailable = true;
    bool assignedMode = false;
};

struct AisGeographicArea
{
    std::optional<double> northEastLongitudeDegrees;
    std::optional<double> northEastLatitudeDegrees;
    std::optional<double> southWestLongitudeDegrees;
    std::optional<double> southWestLatitudeDegrees;
};

struct AisAidToNavigationReport
{
    AisHeader header;
    std::uint8_t aidType = 0;
    std::string name;
    std::string nameExtension;
    bool positionAccuracy = false;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint16_t dimensionToBow = 0;
    std::uint16_t dimensionToStern = 0;
    std::uint8_t dimensionToPort = 0;
    std::uint8_t dimensionToStarboard = 0;
    std::uint8_t positionFixType = 0;
    std::uint8_t utcSecond = 60;
    bool offPosition = false;
    std::uint8_t status = 0;
    bool raim = false;
    bool virtualAid = false;
    bool assignedMode = false;
};

struct AisChannelManagement
{
    AisHeader header;
    std::uint16_t channelA = 2087;
    std::uint16_t channelB = 2088;
    std::uint8_t txRxMode = 0;
    bool lowPower = false;
    bool addressed = false;
    AisGeographicArea area;
    std::array<std::optional<std::uint32_t>, 2> destinationMmsi;
    bool channelABandwidth = false;
    bool channelBBandwidth = false;
    std::uint8_t transitionalZoneSize = 0;
};

struct AisGroupAssignment
{
    AisHeader header;
    AisGeographicArea area;
    std::uint8_t stationType = 0;
    std::uint8_t shipType = 0;
    std::uint8_t txRxMode = 0;
    std::uint8_t reportingInterval = 0;
    std::uint8_t quietTimeMinutes = 0;
};

struct AisFlexibleBinaryMessage
{
    AisHeader header;
    bool addressed = false;
    bool applicationIdentifierPresent = false;
    std::optional<std::uint32_t> destinationMmsi;
    std::optional<std::uint16_t> designatedAreaCode;
    std::optional<std::uint8_t> functionIdentifier;
    std::vector<std::uint8_t> data;
    std::size_t dataBitCount = 0;
    std::optional<bool> itdmaCommunicationState;
    std::optional<std::uint32_t> communicationState;
};

struct AisSatellitePositionReport
{
    AisHeader header;
    bool positionAccuracy = false;
    bool raim = false;
    std::uint8_t navigationalStatus = 15;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint8_t speedOverGroundKnots = 63;
    std::uint16_t courseOverGroundDegrees = 511;
    bool positionLatencyOverFiveSeconds = true;
};

struct AisSingleSlotAidToNavigationReport
{
    AisHeader header;
    std::uint8_t utcSecond = 60;
    std::optional<double> longitudeDegrees;
    std::optional<double> latitudeDegrees;
    std::uint8_t restrictedUse = 0;
    std::uint8_t stationType = 0;
    std::uint8_t aidType = 0;
    std::uint32_t marineResourceNumber = 0;
    std::uint8_t dimensionType = 0;
    std::uint16_t dimensionA = 0;
    std::uint16_t dimensionB = 0;
    bool additionalDimensionData = false;
    bool charted = false;
    std::uint8_t onStationStatus = 0;
    std::uint8_t status = 0;
    bool authenticated = false;
};

class MessageParser
{
  public:
    static std::optional<AisHeader> parseAisHeader(const std::vector<std::uint8_t>&);
    static std::optional<AisPositionReport> parsePositionReport(const std::vector<std::uint8_t>&);
    static std::optional<AisClassBPositionReport>
    parseClassBPositionReport(const std::vector<std::uint8_t>&);
    static std::optional<AisDataLinkManagement>
    parseDataLinkManagement(const std::vector<std::uint8_t>&);
    static std::optional<AisStaticVoyageData>
    parseStaticVoyageData(const std::vector<std::uint8_t>&);
    static std::optional<AisBinaryMessage> parseBinaryMessage(const std::vector<std::uint8_t>&,
                                                              std::size_t bitCount = 0);
    static std::optional<AisAcknowledgement> parseAcknowledgement(const std::vector<std::uint8_t>&,
                                                                  std::size_t bitCount = 0);
    static std::optional<AisSafetyText> parseSafetyText(const std::vector<std::uint8_t>&,
                                                        std::size_t bitCount = 0);
    static std::optional<AisStaticDataReport>
    parseStaticDataReport(const std::vector<std::uint8_t>&);
    static std::optional<AisAircraftPositionReport>
    parseAircraftPositionReport(const std::vector<std::uint8_t>&);
    static std::optional<AisUtcInquiry> parseUtcInquiry(const std::vector<std::uint8_t>&);
    static std::optional<AisUtcDateResponse> parseUtcDateResponse(const std::vector<std::uint8_t>&);
    static std::optional<AisInterrogation> parseInterrogation(const std::vector<std::uint8_t>&,
                                                              std::size_t bitCount = 0);
    static std::optional<AisAssignedModeCommand>
    parseAssignedModeCommand(const std::vector<std::uint8_t>&, std::size_t bitCount = 0);
    static std::optional<AisDgnssBroadcast> parseDgnssBroadcast(const std::vector<std::uint8_t>&,
                                                                std::size_t bitCount = 0);
    static std::optional<AisExtendedClassBPositionReport>
    parseExtendedClassBPositionReport(const std::vector<std::uint8_t>&);
    static std::optional<AisAidToNavigationReport>
    parseAidToNavigationReport(const std::vector<std::uint8_t>&, std::size_t bitCount = 0);
    static std::optional<AisChannelManagement>
    parseChannelManagement(const std::vector<std::uint8_t>&);
    static std::optional<AisGroupAssignment> parseGroupAssignment(const std::vector<std::uint8_t>&);
    static std::optional<AisFlexibleBinaryMessage>
    parseFlexibleBinaryMessage(const std::vector<std::uint8_t>&, std::size_t bitCount = 0);
    static std::optional<AisSatellitePositionReport>
    parseSatellitePositionReport(const std::vector<std::uint8_t>&);
    static std::optional<AisSingleSlotAidToNavigationReport>
    parseSingleSlotAidToNavigationReport(const std::vector<std::uint8_t>&);
    static DdsFrame classify(const DdsFrame&);
};
} // namespace JNVDES100A::VDES
