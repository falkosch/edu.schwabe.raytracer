#include "raytracing/shading/spectral/RGBUpsampling.h"

#include "raytracing/shading/spectral/SigmoidTable.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    namespace
    {
        // The scale of D65 under which it has luminance 1 (the light of white, a flat reflectance of 1):
        // spectrumToXYZ's Y averaged over the hero wavelengths of one wavelength step, 1 nm apart, which together
        // sample the visible range evenly
        [[nodiscard]] Float illuminantScale() noexcept
        {
            constexpr auto Steps = 50;
            auto luminance = Zero<Float8>();
            auto yBarSum = Zero<Float8>();
            for (auto step = 0; step < Steps; ++step)
            {
                const auto wavelengths =
                    wavelengthsAt(LAMBDA_MIN + DELTA_LAMBDA * static_cast<Float>(step) / static_cast<Float>(Steps));
                const auto yBar = cmfAt(wavelengths).yBar;
                luminance = multiplyAdd(illuminantAt(Illuminant::D65, wavelengths), yBar, luminance);
                yBarSum += yBar;
            }
            return horizontalSum(yBarSum) / horizontalSum(luminance);
        }

        // The sigmoid spectrum of a colour within [0, 1] that isn't grey
        [[nodiscard]] Float8 tableSpectrum(const Float4& rgb, const RGBUpsampling& upsampling) noexcept
        {
            return sigmoidSpectrum(SigmoidTable::tables().coefficients(rgb), upsampling.normalized);
        }

        // A grey prepared for colourSpectrum: twice its value times the sigmoid of 0
        [[nodiscard]] Float4 greyColour(const Float4& grey) noexcept
        {
            return blend<false, false, false, true>(Zero<Float4>(), grey * Two<Float4>());
        }

        // A colour within [0, 1] that isn't grey prepared for colourSpectrum: its coefficients, times the scale
        [[nodiscard]] Float4 tableColour(const Float4& rgb, const Float4& scale) noexcept
        {
            return blend<false, false, false, true>(SigmoidTable::tables().coefficients(rgb), scale);
        }
    }

    RGBUpsampling upsamplingAt(const Float8& wavelengths) noexcept
    {
        static const auto Scale = illuminantScale();
        // beyond the visible range a colour's spectrum keeps the value at its end: nothing bounds the sigmoid there
        return RGBUpsampling{
            clamp((wavelengths - Float8(LAMBDA_MIN)) / Float8(LAMBDA_RANGE), Zero<Float8>(), One<Float8>()),
            illuminantAt(Illuminant::D65, wavelengths) * Float8(Scale)
        };
    }

    Float8 rgbToReflectance(const Float4& rgb, const RGBUpsampling& upsampling) noexcept
    {
        const auto clamped = clamp(zeroW(rgb), Zero<Float4>(), One<Float4>());
        // greys (white, black: most surfaces neither emit nor transmit) are flat, without the tables
        if (allTrue3(clamped == xxxx(clamped)))
        {
            return Float8(xxxx(clamped));
        }
        return tableSpectrum(clamped, upsampling);
    }

    Float8 rgbToUnbounded(const Float4& rgb, const RGBUpsampling& upsampling) noexcept
    {
        const auto positive = max(zeroW(rgb), Zero<Float4>());
        if (allTrue3(positive == xxxx(positive)))
        {
            return Float8(xxxx(positive));
        }
        // twice the largest channel (in every lane): the colour per it has a largest channel of 1/2 exactly
        const auto scale = max3v(positive) * Two<Float4>();
        return tableSpectrum(positive / scale, upsampling) * Float8(scale);
    }

    Float8 rgbToIlluminant(const Float4& rgb, const RGBUpsampling& upsampling) noexcept
    {
        return rgbToUnbounded(rgb, upsampling) * upsampling.illuminant;
    }

    // (the same steps as rgbToReflectance and rgbToUnbounded, up to the tables' lookup)
    Float4 reflectanceColour(const Float4& rgb) noexcept
    {
        const auto clamped = clamp(zeroW(rgb), Zero<Float4>(), One<Float4>());
        if (allTrue3(clamped == xxxx(clamped)))
        {
            return greyColour(xxxx(clamped));
        }
        return tableColour(clamped, One<Float4>());
    }

    Float4 unboundedColour(const Float4& rgb) noexcept
    {
        const auto positive = max(zeroW(rgb), Zero<Float4>());
        if (allTrue3(positive == xxxx(positive)))
        {
            return greyColour(xxxx(positive));
        }
        const auto scale = max3v(positive) * Two<Float4>();
        return tableColour(positive / scale, scale);
    }

    Float8 colourSpectrum(const Float4& colour, const RGBUpsampling& upsampling) noexcept
    {
        return sigmoidSpectrum(colour, upsampling.normalized) * Float8(wwww(colour));
    }
}
