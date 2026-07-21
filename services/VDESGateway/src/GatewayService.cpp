#include "GatewayService.h"
#include "Iec61162Codec.h"

namespace JNVDES100A::VDES
{
LayerDescriptor GatewayService::descriptor() const
{
    return {"gateway", "VDES Gateway Layer", "gateway-fastdds-v2", "0.3.0"};
}

std::vector<DdsFrame> GatewayService::processUp(const DdsFrame& frame)
{
    DdsFrame out(frame);
    if (frame.family == "AIS")
    {
        auto fragments = Iec61162Codec::encodeAivdmFragments(frame.payload, 60,
                                                             std::to_string(frame.sequence % 10));
        std::vector<DdsFrame> outputs;
        outputs.reserve(fragments.size());
        for (const auto& fragment : fragments)
        {
            auto sentence = Iec61162Codec::encode(fragment);
            DdsFrame item(out);
            item.payload.assign(sentence.begin(), sentence.end());
            item.primitive = "IEC61162.AIVDM";
            outputs.push_back(std::move(item));
        }
        return outputs;
    }
    return {std::move(out)};
}

std::vector<DdsFrame> GatewayService::processDown(const DdsFrame& frame)
{
    DdsFrame out(frame);
    if (frame.family == "ASM" || frame.family == "VDE")
    {
        out.primitive = frame.family + ".binary";
        return {std::move(out)};
    }
    std::string line(frame.payload.begin(), frame.payload.end());
    auto parsed = Iec61162Codec::parse(line);
    if (!parsed)
        return {};
    if (parsed->formatter == "AIVDM" || parsed->formatter == "AIVDO")
    {
        std::lock_guard<std::mutex> lock(_mutex);
        auto data = _assembler.accept(*parsed);
        if (!data)
            return {};
        out.family = "AIS";
        out.payload = std::move(*data);
        out.primitive = "AIS.binary";
    }
    else
        out.primitive = "IEC61162." + parsed->formatter;
    return {std::move(out)};
}

bool GatewayService::healthy() const
{
    return true;
}
} // namespace JNVDES100A::VDES
