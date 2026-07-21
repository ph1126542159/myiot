#include "NetworkService.h"
#include "Poco/ClassLibrary.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class NetworkBundleActivator final : public LayerBundleActivator<NetworkService>
{
  public:
    NetworkBundleActivator() : LayerBundleActivator("network") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::NetworkBundleActivator)
POCO_END_MANIFEST
