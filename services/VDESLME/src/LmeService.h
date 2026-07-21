#pragma once
#include "SlotTable.h"
#include "VDES/IVdesLayerService.h"
#include <mutex>

namespace JNVDES100A::VDES
{
class LmeService final : public IVdesLayerService
{
  public:
    LayerDescriptor descriptor() const override;
    std::vector<DdsFrame> processUp(const DdsFrame&) override;
    std::vector<DdsFrame> processDown(const DdsFrame&) override;
    bool healthy() const override;
    void applyVdeConfiguration(const VdeTerRuntimeConfiguration&);

  private:
    SlotTable _slots;
    std::mutex _mutex;
};
} // namespace JNVDES100A::VDES
