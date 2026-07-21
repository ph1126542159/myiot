#pragma once
#include "AivdmAssembler.h"
#include "VDES/IVdesLayerService.h"
#include <mutex>

namespace JNVDES100A::VDES
{
class GatewayService final : public IVdesLayerService
{
  public:
    LayerDescriptor descriptor() const override;
    std::vector<DdsFrame> processUp(const DdsFrame&) override;
    std::vector<DdsFrame> processDown(const DdsFrame&) override;
    bool healthy() const override;

  private:
    AivdmAssembler _assembler;
    std::mutex _mutex;
};
} // namespace JNVDES100A::VDES
