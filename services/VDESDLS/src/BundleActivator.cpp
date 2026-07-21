#include "DlsService.h"
#include "Poco/ClassLibrary.h"
#include "VDES/LayerBundleActivator.h"

namespace JNVDES100A::VDES
{
class DlsBundleActivator final : public LayerBundleActivator<DlsService>
{
  public:
    DlsBundleActivator() : LayerBundleActivator("dls") {}
};
} // namespace JNVDES100A::VDES
POCO_BEGIN_MANIFEST(Poco::OSP::BundleActivator)
POCO_EXPORT_CLASS(JNVDES100A::VDES::DlsBundleActivator)
POCO_END_MANIFEST
