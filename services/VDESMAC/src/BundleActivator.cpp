#include "MacService.h"
#include "Poco/ClassLibrary.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class MacBundleActivator final : public LayerBundleActivator<MacService>
{
  public:
    MacBundleActivator() : LayerBundleActivator("mac") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::MacBundleActivator)
POCO_END_MANIFEST
