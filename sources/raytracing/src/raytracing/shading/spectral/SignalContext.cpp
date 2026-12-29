#include "raytracing/shading/spectral/SignalContext.h"

#include "raytracing/shading/color/primaries.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    SignalContext SignalContext::ofObserver(const XYZContext& xyz) noexcept
    {
        return SignalContext{
            {xyz.cmf.xBar, xyz.cmf.yBar, xyz.cmf.zBar}, Float4(xyz.rcpYBarSum), color::XYZToSRGBLinear(), OneY<Float4>()
        };
    }

    Float4 SignalContext::signalOf(const Spectrum& spectrum) const noexcept
    {
        return weighedSums(spectrum, weights[0], weights[1], weights[2]) * normalization;
    }

    RGBS SignalContext::displayOf(const Spectrum& spectrum) const noexcept
    {
        return RGBS{toDisplay * signalOf(spectrum)};
    }

    Float SignalContext::brightnessOf(const Spectrum& spectrum) const noexcept
    {
        return dot3(signalOf(spectrum), brightness);
    }
}
