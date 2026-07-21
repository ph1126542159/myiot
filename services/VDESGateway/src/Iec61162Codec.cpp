#include "Iec61162Codec.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace JNVDES100A::VDES
{
namespace
{
unsigned hex(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return 16;
}

std::vector<std::string> split(const std::string& s)
{
    std::vector<std::string> v;
    std::size_t p = 0;
    while (true)
    {
        auto n = s.find(',', p);
        v.push_back(s.substr(p, n - p));
        if (n == std::string::npos)
            break;
        p = n + 1;
    }
    return v;
}
} // namespace

std::optional<Iec61162Sentence> Iec61162Codec::parse(const std::string& line)
{
    if (line.size() < 7 || (line[0] != '!' && line[0] != '$'))
        return std::nullopt;
    auto star = line.find('*');
    if (star == std::string::npos || star + 2 >= line.size())
        return std::nullopt;
    std::uint8_t sum = 0;
    for (std::size_t i = 1; i < star; ++i)
        sum ^= static_cast<std::uint8_t>(line[i]);
    auto hi = hex(line[star + 1]), lo = hex(line[star + 2]);
    if (hi > 15 || lo > 15 || sum != (hi << 4 | lo))
        return std::nullopt;
    auto parts = split(line.substr(1, star - 1));
    if (parts.empty())
        return std::nullopt;
    Iec61162Sentence out;
    out.start = line[0];
    out.formatter = parts.front();
    out.fields.assign(parts.begin() + 1, parts.end());
    return out;
}

std::string Iec61162Codec::encode(const Iec61162Sentence& s)
{
    std::string body = s.formatter;
    for (const auto& f : s.fields)
        body += "," + f;
    std::uint8_t sum = 0;
    for (char c : body)
        sum ^= static_cast<std::uint8_t>(c);
    std::ostringstream out;
    out << s.start << body << '*' << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
        << unsigned(sum) << "\r\n";
    return out.str();
}

std::optional<std::vector<std::uint8_t>> Iec61162Codec::decodeAivdm(const Iec61162Sentence& s)
{
    if ((s.formatter != "AIVDM" && s.formatter != "AIVDO") || s.fields.size() < 6 ||
        s.fields[0] != "1" || s.fields[1] != "1")
        return std::nullopt;
    unsigned fill = 0;
    try
    {
        fill = std::stoul(s.fields[5]);
    }
    catch (...)
    {
        return std::nullopt;
    }
    if (fill > 5)
        return std::nullopt;
    std::vector<bool> bits;
    for (unsigned char c : s.fields[4])
    {
        int value = int(c) - 48;
        if (value > 40)
            value -= 8;
        if (value < 0 || value > 63)
            return std::nullopt;
        for (int i = 5; i >= 0; --i)
            bits.push_back((value >> i) & 1);
    }
    if (fill > bits.size())
        return std::nullopt;
    bits.resize(bits.size() - fill);
    std::vector<std::uint8_t> out((bits.size() + 7) / 8, 0);
    for (std::size_t i = 0; i < bits.size(); ++i)
        if (bits[i])
            out[i / 8] |= std::uint8_t(1U << (7 - i % 8));
    return out;
}

Iec61162Sentence Iec61162Codec::encodeAivdm(const std::vector<std::uint8_t>& data, bool own)
{
    std::vector<bool> bits;
    for (auto b : data)
        for (int i = 7; i >= 0; --i)
            bits.push_back((b >> i) & 1);
    const auto fill = unsigned((6 - bits.size() % 6) % 6);
    bits.resize(bits.size() + fill, false);
    std::string armored;
    for (std::size_t p = 0; p < bits.size(); p += 6)
    {
        unsigned v = 0;
        for (unsigned i = 0; i < 6; ++i)
            v = (v << 1) | bits[p + i];
        armored.push_back(char(v + (v < 40 ? 48 : 56)));
    }
    Iec61162Sentence s;
    s.start = '!';
    s.formatter = own ? "AIVDO" : "AIVDM";
    s.fields = {"1", "1", "", "A", armored, std::to_string(fill)};
    return s;
}

std::vector<Iec61162Sentence>
Iec61162Codec::encodeAivdmFragments(const std::vector<std::uint8_t>& data,
                                    std::size_t maxArmoredChars, const std::string& sequentialId,
                                    bool own)
{
    if (maxArmoredChars == 0)
        return {};
    auto complete = encodeAivdm(data, own);
    const auto& armored = complete.fields[4];
    const auto count =
        std::max<std::size_t>(1, (armored.size() + maxArmoredChars - 1) / maxArmoredChars);
    if (count > 9 || (count > 1 && sequentialId.empty()))
        return {};
    std::vector<Iec61162Sentence> result;
    result.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        Iec61162Sentence fragment = complete;
        fragment.fields[0] = std::to_string(count);
        fragment.fields[1] = std::to_string(i + 1);
        fragment.fields[2] = count == 1 ? "" : sequentialId;
        fragment.fields[4] = armored.substr(i * maxArmoredChars, maxArmoredChars);
        fragment.fields[5] = i + 1 == count ? complete.fields[5] : "0";
        result.push_back(std::move(fragment));
    }
    return result;
}
} // namespace JNVDES100A::VDES
