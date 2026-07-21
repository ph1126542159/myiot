#pragma once
#include "VDES/IVdesLayerService.h"
#include "VdeTerResourceController.h"
#include "VdeTerSessionManager.h"
#include <mutex>

namespace JNVDES100A::VDES
{
class DlsService final : public IVdesLayerService
{
  public:
    LayerDescriptor descriptor() const override;
    std::vector<DdsFrame> processUp(const DdsFrame&) override;
    std::vector<DdsFrame> processDown(const DdsFrame&) override;
    bool healthy() const override;

  private:
    VdeTerSessionManager _sessions;
    VdeTerResourceController _resources;
    std::mutex _mutex;
};
} // namespace JNVDES100A::VDES
