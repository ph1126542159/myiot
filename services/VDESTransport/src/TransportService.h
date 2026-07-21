#pragma once
#include "ReliableArq.h"
#include "SegmentCodec.h"
#include "VDES/IVdesLayerService.h"
#include <mutex>

namespace JNVDES100A::VDES
{
class TransportService final : public IVdesLayerService
{
  public:
    LayerDescriptor descriptor() const override;
    std::vector<DdsFrame> processUp(const DdsFrame&) override;
    std::vector<DdsFrame> processDown(const DdsFrame&) override;
    bool healthy() const override;

  private:
    SegmentCodec _codec;
    ReliableArq _arq;
    std::mutex _mutex;
};
} // namespace JNVDES100A::VDES
