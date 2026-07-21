#pragma once

#include "VDES/IVdesLayerService.h"
#include "VDES/LayerDdsEndpoint.h"

#include "Poco/OSP/BundleActivator.h"
#include "Poco/OSP/BundleContext.h"
#include "Poco/OSP/Properties.h"
#include "Poco/OSP/ServiceRef.h"
#include "Poco/OSP/ServiceRegistry.h"

#include <memory>
#include <string>

namespace JNVDES100A::VDES
{

template <typename ServiceType> class LayerBundleActivator : public Poco::OSP::BundleActivator
{
  public:
    explicit LayerBundleActivator(std::string layerId) : _layerId(std::move(layerId)) {}

    void start(Poco::OSP::BundleContext::Ptr context) override
    {
        _service = new ServiceType;
        Poco::OSP::Properties properties;
        properties.set("layer.id", _layerId);
        properties.set("implementation", _service->descriptor().implementation);
        _serviceRef =
            context->registry().registerService(serviceName(_layerId), _service, properties);
        _ddsEndpoint = std::make_unique<LayerDdsEndpoint>(_layerId, _service);
        _ddsEndpoint->start();
        context->logger().information("VDES layer bundle started: " + _layerId);
    }

    void stop(Poco::OSP::BundleContext::Ptr context) override
    {
        _ddsEndpoint.reset();
        if (_serviceRef)
        {
            context->registry().unregisterService(_serviceRef);
            _serviceRef = nullptr;
        }
        _service = nullptr;
        context->logger().information("VDES layer bundle stopped: " + _layerId);
    }

  private:
    std::string _layerId;
    IVdesLayerService::Ptr _service;
    Poco::OSP::ServiceRef::Ptr _serviceRef;
    std::unique_ptr<LayerDdsEndpoint> _ddsEndpoint;
};

} // namespace JNVDES100A::VDES
