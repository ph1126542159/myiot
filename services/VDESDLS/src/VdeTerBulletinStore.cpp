#include "VdeTerBulletinStore.h"
#include <algorithm>
#include <limits>

namespace JNVDES100A::VDES
{
bool VdeTerBulletinStore::install(std::uint32_t sourceId, std::uint8_t controlStationId,
                                  std::uint16_t version,
                                  const std::vector<std::uint8_t>& encodedPayload,
                                  const VdeTerBulletinCodec::Authenticator& authenticator)
{
    auto bulletin = VdeTerBulletinCodec::decode(encodedPayload);
    auto configuration =
        VdeTerBulletinCodec::authenticatedRuntimeConfiguration(encodedPayload, authenticator);
    if (!bulletin || !configuration || bulletin->validityMinutes == 0)
        return false;
    const auto expiry = std::uint64_t(bulletin->startTimeSecondsSince2000) +
                        std::uint64_t(bulletin->validityMinutes) * 60;
    if (expiry > std::numeric_limits<std::uint32_t>::max())
        return false;

    VdeTerActiveBulletin active;
    active.sourceId = sourceId;
    active.controlStationId = controlStationId;
    active.version = version;
    active.priority = bulletin->serviceArea.priority;
    active.startTimeSecondsSince2000 = bulletin->startTimeSecondsSince2000;
    active.expiryTimeSecondsSince2000 = static_cast<std::uint32_t>(expiry);
    active.configuration = std::move(*configuration);
    auto existing = std::find_if(_entries.begin(), _entries.end(),
                                 [&](const Entry& entry)
                                 {
                                     return entry.active.sourceId == sourceId &&
                                            entry.active.controlStationId == controlStationId &&
                                            entry.active.version == version;
                                 });
    if (existing != _entries.end())
        existing->active = std::move(active);
    else
        _entries.push_back({std::move(active)});
    return true;
}

std::optional<VdeTerActiveBulletin> VdeTerBulletinStore::select(std::uint32_t nowSecondsSince2000)
{
    _entries.erase(
        std::remove_if(_entries.begin(), _entries.end(), [&](const Entry& entry)
                       { return nowSecondsSince2000 >= entry.active.expiryTimeSecondsSince2000; }),
        _entries.end());
    const Entry* best = nullptr;
    for (const auto& entry : _entries)
    {
        const auto& candidate = entry.active;
        if (nowSecondsSince2000 < candidate.startTimeSecondsSince2000)
            continue;
        if (!best || candidate.priority < best->active.priority ||
            (candidate.priority == best->active.priority &&
             candidate.startTimeSecondsSince2000 > best->active.startTimeSecondsSince2000) ||
            (candidate.priority == best->active.priority &&
             candidate.startTimeSecondsSince2000 == best->active.startTimeSecondsSince2000 &&
             candidate.version > best->active.version))
            best = &entry;
    }
    return best ? std::optional<VdeTerActiveBulletin>(best->active) : std::nullopt;
}
} // namespace JNVDES100A::VDES
