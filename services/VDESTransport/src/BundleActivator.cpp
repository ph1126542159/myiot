#include "Poco/ClassLibrary.h"
#include "TransportService.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class TransportBundleActivator final : public LayerBundleActivator<TransportService>
{
  public:
    TransportBundleActivator() : LayerBundleActivator("transport") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::TransportBundleActivator)
POCO_END_MANIFEST
