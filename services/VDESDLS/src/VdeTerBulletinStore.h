#pragma once
#include "VdeTerBulletinCodec.h"
#include <cstdint>
#include <optional>
#include <vector>

namespace JNVDES100A::VDES
{
struct VdeTerActiveBulletin
{
    std::uint32_t sourceId = 0;
    std::uint8_t controlStationId = 0;
    std::uint16_t version = 0;
    std::uint8_t priority = 0;
    std::uint32_t startTimeSecondsSince2000 = 0;
    std::uint32_t expiryTimeSecondsSince2000 = 0;
    VdeTerRuntimeConfiguration configuration;
};

class VdeTerBulletinStore
{
  public:
    bool install(std::uint32_t sourceId, std::uint8_t controlStationId, std::uint16_t version,
                 const std::vector<std::uint8_t>& encodedPayload,
                 const VdeTerBulletinCodec::Authenticator& authenticator);
    std::optional<VdeTerActiveBulletin> select(std::uint32_t nowSecondsSince2000);

    std::size_t size() const
    {
        return _entries.size();
    }

  private:
    struct Entry
    {
        VdeTerActiveBulletin active;
    };

    std::vector<Entry> _entries;
};
} // namespace JNVDES100A::VDES
