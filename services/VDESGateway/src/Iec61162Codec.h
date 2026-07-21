#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace JNVDES100A::VDES
{
struct Iec61162Sentence
{
    char start = '$';
    std::string formatter;
    std::vector<std::string> fields;
};

class Iec61162Codec
{
  public:
    static std::optional<Iec61162Sentence> parse(const std::string&);
    static std::string encode(const Iec61162Sentence&);
    static std::optional<std::vector<std::uint8_t>> decodeAivdm(const Iec61162Sentence&);
    static Iec61162Sentence encodeAivdm(const std::vector<std::uint8_t>&, bool ownVessel = false);
    static std::vector<Iec61162Sentence> encodeAivdmFragments(const std::vector<std::uint8_t>&,
                                                              std::size_t maxArmoredChars = 60,
                                                              const std::string& sequentialId = "0",
                                                              bool ownVessel = false);
};
} // namespace JNVDES100A::VDES
