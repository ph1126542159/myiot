#include "GatewayService.h"
#include "Poco/ClassLibrary.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class GatewayBundleActivator final : public LayerBundleActivator<GatewayService>
{
  public:
    GatewayBundleActivator() : LayerBundleActivator("gateway") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::GatewayBundleActivator)
POCO_END_MANIFEST
