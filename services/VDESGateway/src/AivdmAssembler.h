#pragma once

#include "Iec61162Codec.h"

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace JNVDES100A::VDES
{
class AivdmAssembler
{
  public:
    std::optional<std::vector<std::uint8_t>>
    accept(const Iec61162Sentence& sentence,
           std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());
    void expire(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

  private:
    struct Assembly
    {
        std::vector<std::optional<Iec61162Sentence>> fragments;
        std::chrono::steady_clock::time_point updated;
    };

    std::map<std::string, Assembly> _assemblies;
};
} // namespace JNVDES100A::VDES
