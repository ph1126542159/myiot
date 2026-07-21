#include "LmeService.h"
#include "Poco/ClassLibrary.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class LmeBundleActivator final : public LayerBundleActivator<LmeService>
{
  public:
    LmeBundleActivator() : LayerBundleActivator("lme") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::LmeBundleActivator)
POCO_END_MANIFEST
