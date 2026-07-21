#include "AivdmAssembler.h"

#include <limits>

namespace JNVDES100A::VDES
{
namespace
{
std::optional<unsigned> number(const std::string& text)
{
    try
    {
        std::size_t used = 0;
        const auto value = std::stoul(text, &used);
        if (used != text.size() || value > std::numeric_limits<unsigned>::max())
            return std::nullopt;
        return static_cast<unsigned>(value);
    }
    catch (...)
    {
        return std::nullopt;
    }
}
} // namespace

std::optional<std::vector<std::uint8_t>>
AivdmAssembler::accept(const Iec61162Sentence& sentence, std::chrono::steady_clock::time_point now)
{
    if ((sentence.formatter != "AIVDM" && sentence.formatter != "AIVDO") ||
        sentence.fields.size() < 6)
        return std::nullopt;
    const auto count = number(sentence.fields[0]);
    const auto index = number(sentence.fields[1]);
    if (!count || !index || *count == 0 || *count > 9 || *index == 0 || *index > *count)
        return std::nullopt;
    if (*count == 1)
        return Iec61162Codec::decodeAivdm(sentence);
    if (sentence.fields[2].empty())
        return std::nullopt;

    const std::string key =
        sentence.formatter + "|" + sentence.fields[2] + "|" + sentence.fields[3];
    auto& assembly = _assemblies[key];
    if (assembly.fragments.empty())
        assembly.fragments.resize(*count);
    if (assembly.fragments.size() != *count)
    {
        _assemblies.erase(key);
        return std::nullopt;
    }
    assembly.fragments[*index - 1] = sentence;
    assembly.updated = now;
    for (const auto& fragment : assembly.fragments)
        if (!fragment)
            return std::nullopt;

    Iec61162Sentence joined = sentence;
    joined.fields = {"1", "1", "", sentence.fields[3], "", "0"};
    for (std::size_t i = 0; i < assembly.fragments.size(); ++i)
    {
        joined.fields[4] += assembly.fragments[i]->fields[4];
        if (i + 1 == assembly.fragments.size())
            joined.fields[5] = assembly.fragments[i]->fields[5];
    }
    _assemblies.erase(key);
    return Iec61162Codec::decodeAivdm(joined);
}

void AivdmAssembler::expire(std::chrono::steady_clock::time_point now)
{
    for (auto it = _assemblies.begin(); it != _assemblies.end();)
        if (now - it->second.updated > std::chrono::seconds(10))
            it = _assemblies.erase(it);
        else
            ++it;
}
} // namespace JNVDES100A::VDES
