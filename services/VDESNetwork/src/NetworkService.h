#pragma once
#include "NetworkScheduler.h"
#include "VDES/IVdesLayerService.h"
#include <mutex>

namespace JNVDES100A::VDES
{
class NetworkService final : public IVdesLayerService
{
  public:
    LayerDescriptor descriptor() const override;
    std::vector<DdsFrame> processUp(const DdsFrame&) override;
    std::vector<DdsFrame> processDown(const DdsFrame&) override;
    bool healthy() const override;
    void applyVdeConfiguration(const VdeTerRuntimeConfiguration&);

  private:
    NetworkScheduler _scheduler;
    std::mutex _mutex;
};
} // namespace JNVDES100A::VDES
