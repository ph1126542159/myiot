#pragma once
#include "VDES/IVdesLayerService.h"

namespace JNVDES100A::VDES
{
class ApplicationService final : public IVdesLayerService
{
  public:
    LayerDescriptor descriptor() const override;
    std::vector<DdsFrame> processUp(const DdsFrame&) override;
    std::vector<DdsFrame> processDown(const DdsFrame&) override;
    bool healthy() const override;
};
} // namespace JNVDES100A::VDES
