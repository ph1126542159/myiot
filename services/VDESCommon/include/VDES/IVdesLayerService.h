#pragma once

#include "Poco/AutoPtr.h"
#include "Poco/OSP/Service.h"
#include "VDES/DdsFrame.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace JNVDES100A::VDES
{

struct LayerDescriptor
{
    std::string id;
    std::string name;
    std::string implementation;
    std::string version;
};

class IVdesLayerService : public Poco::OSP::Service
{
  public:
    using Ptr = Poco::AutoPtr<IVdesLayerService>;

    virtual LayerDescriptor descriptor() const = 0;
    virtual std::vector<DdsFrame> processUp(const DdsFrame& frame) = 0;
    virtual std::vector<DdsFrame> processDown(const DdsFrame& frame) = 0;
    virtual bool healthy() const = 0;
    ~IVdesLayerService() override = default;
};

inline std::string serviceName(const std::string& layerId)
{
    return "io.jnvdes100a.vdes.layer." + layerId;
}

} // namespace JNVDES100A::VDES
