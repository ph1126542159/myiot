#include "ApplicationService.h"
#include "Poco/ClassLibrary.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class ApplicationBundleActivator final : public LayerBundleActivator<ApplicationService>
{
  public:
    ApplicationBundleActivator() : LayerBundleActivator("application") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::ApplicationBundleActivator)
POCO_END_MANIFEST
