#include "VdeTerBulletinAssembler.h"

namespace JNVDES100A::VDES
{
std::optional<std::vector<std::uint8_t>>
VdeTerBulletinAssembler::accept(const VdeTerMessage& message)
{
    const Key key{message.sourceId, message.controlStationId, message.bulletinBoardVersion};
    if (message.type == VdeTerMessageType::BulletinStart)
    {
        if (message.fragmentCount == 0 || message.fragmentCount > 6)
            return std::nullopt;
        if (message.fragmentCount == 1)
            return message.payload;
        Assembly assembly;
        assembly.expectedFragments = message.fragmentCount;
        assembly.payload = message.payload;
        assembly.updated = std::chrono::steady_clock::now();
        _assemblies[key] = std::move(assembly);
        return std::nullopt;
    }
    if (message.type != VdeTerMessageType::BulletinContinuation &&
        message.type != VdeTerMessageType::BulletinEnd)
        return std::nullopt;
    auto it = _assemblies.find(key);
    if (it == _assemblies.end())
        return std::nullopt;
    auto& assembly = it->second;
    const bool isEnd = message.type == VdeTerMessageType::BulletinEnd;
    const bool expectedEnd = assembly.nextFragment == assembly.expectedFragments;
    if (message.fragmentNumber != assembly.nextFragment || isEnd != expectedEnd)
    {
        _assemblies.erase(it);
        return std::nullopt;
    }
    assembly.payload.insert(assembly.payload.end(), message.payload.begin(), message.payload.end());
    assembly.updated = std::chrono::steady_clock::now();
    ++assembly.nextFragment;
    if (!isEnd)
        return std::nullopt;
    auto payload = std::move(assembly.payload);
    _assemblies.erase(it);
    return payload;
}

void VdeTerBulletinAssembler::expire(std::chrono::steady_clock::time_point now)
{
    for (auto it = _assemblies.begin(); it != _assemblies.end();)
        if (now - it->second.updated > std::chrono::minutes(1))
            it = _assemblies.erase(it);
        else
            ++it;
}
} // namespace JNVDES100A::VDES
