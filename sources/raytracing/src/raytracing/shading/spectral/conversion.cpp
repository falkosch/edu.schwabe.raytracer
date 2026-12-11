#include "raytracing/shading/spectral/conversion.h"

#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/wavelengths.h"
#include "raytracing/shading/color/primaries.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    XYZContext makeXYZContext(const Float heroLambda) noexcept
    {
        const auto cmf = cmfAt(wavelengthsAt(heroLambda));
        return XYZContext{cmf, reciprocal(horizontalSum(cmf.yBar))};
    }

    XYZContext makeBinnedXYZContext() noexcept
    {
        // the bins' integrals by 1 nm cells at their middles (exact for the table's linear pieces), the 8 bins' cells
        // 50 nm apart at a time
        auto bins = CmfSample{Zero<Float8>(), Zero<Float8>(), Zero<Float8>()};
        for (auto step = Zero<ASizeT>(); step < static_cast<ASizeT>(DELTA_LAMBDA); ++step)
        {
            const auto cmf = cmfAt(wavelengthsAt(LAMBDA_MIN + static_cast<Float>(step) + Half<Float>()));
            bins.xBar += cmf.xBar;
            bins.yBar += cmf.yBar;
            bins.zBar += cmf.zBar;
        }
        return XYZContext{bins, reciprocal(horizontalSum(bins.yBar))};
    }

    Float4 spectrumToXYZ(const Spectrum& s, const XYZContext& ctx) noexcept
    {
        // the three sums in the lanes of one vector, in horizontalSum's order (the halves first, then (x + w) +
        // (y + z) within the four lanes): the images keep their bytes
        const auto xs = s.data * ctx.cmf.xBar;
        const auto ys = s.data * ctx.cmf.yBar;
        const auto zs = s.data * ctx.cmf.zBar;
        const auto terms = transpose(Float4x4(
            lowerHalf(xs) + upperHalf(xs), lowerHalf(ys) + upperHalf(ys), lowerHalf(zs) + upperHalf(zs),
            Zero<Float4>()
        ));
        return ((terms.soaX + terms.soaW) + (terms.soaY + terms.soaZ)) * Float4(ctx.rcpYBarSum);
    }

    RGBS xyzToDisplayRGB(const Float4& xyz) noexcept
    {
        return RGBS{color::XYZToSRGBLinear() * xyz};
    }
}
