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
