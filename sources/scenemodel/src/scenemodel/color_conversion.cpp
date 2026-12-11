#include "scenemodel/color_conversion.h"
#include "../stdafx.h"

#include <raytracing/shading/color/primaries.h>
#include <raytracing/shading/spectral/blackbody.h>
#include <raytracing/shading/spectral/cmf.h>
#include <raytracing/shading/spectral/illuminants.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>
#include <raytracing/shading/spectral/RGBUpsampling.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include "scenemodel/spectrum_compilation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace scenemodel
{
    namespace
    {
        // The hero wavelengths illuminantXYZ integrates over: eight wavelengths each, 1 nm apart in all
        constexpr int IntegrationSteps = 50;

        // The CIE xy chromaticity of D65, for colours without one
        constexpr auto D65X = static_cast<Float>(0.3127);
        constexpr auto D65Y = static_cast<Float>(0.3290);

        [[nodiscard]] Float decode(const Float encoded) noexcept
        {
            const auto magnitude = std::abs(encoded);
            const auto linear =
                magnitude <= static_cast<Float>(0.04045)
                    ? magnitude / static_cast<Float>(12.92)
                    : std::pow(
                          (magnitude + static_cast<Float>(0.055)) / static_cast<Float>(1.055), static_cast<Float>(2.4)
                      );
            return std::copysign(linear, encoded);
        }

        [[nodiscard]] Float encode(const Float linear) noexcept
        {
            const auto magnitude = std::abs(linear);
            const auto encoded =
                magnitude <= static_cast<Float>(0.0031308)
                    ? magnitude * static_cast<Float>(12.92)
                    : static_cast<Float>(1.055) * std::pow(magnitude, One<Float>() / static_cast<Float>(2.4))
                          - static_cast<Float>(0.055);
            return std::copysign(encoded, linear);
        }

        Float8 illuminantSpectrum(const ColorSpace space, const Float kelvin, const Float8& wavelengths) noexcept
        {
            switch (space)
            {
            case ColorSpace::Blackbody: return raytracer::spectral::blackbody(kelvin, wavelengths);
            case ColorSpace::D65:
                return raytracer::spectral::illuminantAt(raytracer::spectral::Illuminant::D65, wavelengths);
            case ColorSpace::IlluminantA:
                return raytracer::spectral::illuminantAt(raytracer::spectral::Illuminant::A, wavelengths);
            default: return Zero<Float8>();
            }
        }

        // The XYZ of a banded spectrum at luminance 1 (none without any)
        [[nodiscard]] Float3 bandedXYZ(const raytracer::spectral::CumulativeSpectrum& spectrum) noexcept
        {
            const auto xyz = spectrum.xyz();
            const auto luminance = yyyy(xyz);
            return convert<Float3>(select(luminance > Zero<Float4>(), xyz / luminance, Zero<Float4>()));
        }

        // The colour of a narrow band at luminance 1
        [[nodiscard]] Float3 narrowBandXYZ(const Float peak, const Float width) noexcept
        {
            return bandedXYZ(raytracer::spectral::CumulativeSpectrum::narrowBand(peak, width));
        }

        // The angle of a chromaticity around D65's, unwrapped across the purples: it falls from about 4.30 at 380 nm
        // to -0.15 at 780 nm along the spectrum without a jump (the purples between the ends lie beyond either end)
        [[nodiscard]] Float hueAngle(const Float3& xyY) noexcept
        {
            constexpr auto PurpleCut = static_cast<Float>(-1.07);
            constexpr auto Turn = static_cast<Float>(2) * std::numbers::pi_v<Float>;
            const auto angle = std::atan2(y(xyY) - D65Y, x(xyY) - D65X);
            return angle < PurpleCut ? angle + Turn : angle;
        }

        // How far a chromaticity lies from D65's
        [[nodiscard]] Float whiteDistance(const Float3& xyY) noexcept
        {
            return std::hypot(x(xyY) - D65X, y(xyY) - D65Y);
        }

        // Bisections of a band's peak and width: 16 steps narrow 400 nm to 0.006 nm. Each step builds a band, whose
        // spectrum and colour are computed 8 wavelengths at a time; the steps depend on each other
        constexpr auto BisectionSteps = 16;

        // The peak of the band of the width whose hue is the angle (its hue falls with the peak), the nearer end of the
        // spectrum for a purple
        [[nodiscard]] Float peakOfHue(const Float hue, const Float width) noexcept
        {
            auto shorter = raytracer::spectral::LAMBDA_MIN;
            auto longer = raytracer::spectral::LAMBDA_MAX;
            for (auto step = 0; step < BisectionSteps; ++step)
            {
                const auto middle = Half<Float>() * (shorter + longer);
                if (hueAngle(xyzToXyY(narrowBandXYZ(middle, width))) > hue)
                {
                    shorter = middle;
                }
                else
                {
                    longer = middle;
                }
            }
            return Half<Float>() * (shorter + longer);
        }

        // A narrow band of the colour's hue and purity: the width (up to 400 nm) whose band of the colour's hue lies as
        // far from D65 as the colour does (a band of a peak widened turns towards the yellow, where y-bar weighs it
        // most: its peak follows the hue). The hue comes first: from 550 nm on the spectral locus is nearly straight,
        // so a band of an orange or red hue stays saturated however wide (0.27 from D65 and more, where an sRGB
        // orange may lie at 0.2), and the widest band that still has the hue is as near as a band comes
        [[nodiscard]] Color narrowBandOf(const Float3& xyz) noexcept
        {
            constexpr auto HueTolerance = static_cast<Float>(2e-3);
            const auto xyY = xyzToXyY(xyz);
            const auto hue = hueAngle(xyY);
            const auto target = whiteDistance(xyY);
            // whether the band of the width can have the hue and lies farther from D65 than the colour
            const auto tooNarrow = [&](const Float width)
            {
                const auto band = xyzToXyY(narrowBandXYZ(peakOfHue(hue, width), width));
                return std::abs(hueAngle(band) - hue) < HueTolerance && whiteDistance(band) > target;
            };
            auto narrow = Zero<Float>();
            auto wide = static_cast<Float>(400);
            if (tooNarrow(wide))
            {
                // even the widest band of the hue lies farther from D65: it is as near as a band comes
                narrow = wide;
            }
            else
            {
                for (auto step = 0; step < BisectionSteps; ++step)
                {
                    const auto middle = Half<Float>() * (narrow + wide);
                    if (tooNarrow(middle))
                    {
                        narrow = middle;
                    }
                    else
                    {
                        wide = middle;
                    }
                }
            }
            // a tenth of a nm is as fine as the explorer shows it
            constexpr auto Tenths = static_cast<Float>(10);
            const auto width = std::round(Half<Float>() * (narrow + wide) * Tenths) / Tenths;
            return Color::narrowBand(std::round(peakOfHue(hue, width) * Tenths) / Tenths, width);
        }

        // CIE 1960 uv of XYZ
        [[nodiscard]] std::array<Float, 2> uv(const Float3& xyz) noexcept
        {
            const auto denominator = x(xyz) + static_cast<Float>(15) * y(xyz) + static_cast<Float>(3) * z(xyz);
            if (!(denominator > Zero<Float>()))
            {
                return {Zero<Float>(), Zero<Float>()};
            }
            return {static_cast<Float>(4) * x(xyz) / denominator, static_cast<Float>(6) * y(xyz) / denominator};
        }
    }

    Float3 srgbToLinear(const Float3& encoded) noexcept
    {
        return Float3(decode(x(encoded)), decode(y(encoded)), decode(z(encoded)));
    }

    Float3 linearToSRGB(const Float3& linear) noexcept
    {
        return Float3(encode(x(linear)), encode(y(linear)), encode(z(linear)));
    }

    Float3 hsvToRGB(const Float3& hsv) noexcept
    {
        const auto hue = x(hsv) - static_cast<Float>(360) * std::floor(x(hsv) / static_cast<Float>(360));
        const auto saturation = std::clamp(y(hsv), Zero<Float>(), One<Float>());
        const auto value = z(hsv);
        const auto sector = hue / static_cast<Float>(60);
        const auto index = std::min(static_cast<int>(std::floor(sector)), 5);
        const auto fraction = sector - static_cast<Float>(index);
        const auto p = value * (One<Float>() - saturation);
        const auto q = value * (One<Float>() - saturation * fraction);
        const auto t = value * (One<Float>() - saturation * (One<Float>() - fraction));
        switch (index)
        {
        case 0: return Float3(value, t, p);
        case 1: return Float3(q, value, p);
        case 2: return Float3(p, value, t);
        case 3: return Float3(p, q, value);
        case 4: return Float3(t, p, value);
        default: return Float3(value, p, q);
        }
    }

    Float3 rgbToHSV(const Float3& rgb) noexcept
    {
        const auto red = x(rgb);
        const auto green = y(rgb);
        const auto blue = z(rgb);
        const auto maximum = std::max({red, green, blue});
        const auto minimum = std::min({red, green, blue});
        const auto delta = maximum - minimum;
        const auto saturation = maximum > Zero<Float>() ? delta / maximum : Zero<Float>();
        auto hue = Zero<Float>();
        if (delta > Zero<Float>())
        {
            if (maximum == red)
            {
                hue = static_cast<Float>(60) * std::fmod((green - blue) / delta, static_cast<Float>(6));
            }
            else if (maximum == green)
            {
                hue = static_cast<Float>(60) * ((blue - red) / delta + Two<Float>());
            }
            else
            {
                hue = static_cast<Float>(60) * ((red - green) / delta + static_cast<Float>(4));
            }
            if (hue < Zero<Float>())
            {
                hue += static_cast<Float>(360);
            }
        }
        return Float3(hue, saturation, maximum);
    }

    Float3 linearSRGBToXYZ(const Float3& rgb) noexcept
    {
        return convert<Float3>(raytracer::color::sRGBLinearToXYZ() * convert<Float4>(rgb));
    }

    Float3 xyzToLinearSRGB(const Float3& xyz) noexcept
    {
        return convert<Float3>(raytracer::color::XYZToSRGBLinear() * convert<Float4>(xyz));
    }

    Float3 xyzToXyY(const Float3& xyz) noexcept
    {
        const auto sum = x(xyz) + y(xyz) + z(xyz);
        if (!(sum > Zero<Float>()))
        {
            return Float3(D65X, D65Y, Zero<Float>());
        }
        return Float3(x(xyz) / sum, y(xyz) / sum, y(xyz));
    }

    Float3 xyYToXYZ(const Float3& xyY) noexcept
    {
        const auto chromaX = x(xyY);
        const auto chromaY = y(xyY);
        const auto luminanceY = z(xyY);
        if (!(chromaY > Zero<Float>()))
        {
            return Zero<Float3>();
        }
        return Float3(
            chromaX * luminanceY / chromaY, luminanceY, (One<Float>() - chromaX - chromaY) * luminanceY / chromaY
        );
    }

    bool isSpectral(const ColorSpace space) noexcept
    {
        return space == ColorSpace::Blackbody || space == ColorSpace::D65 || space == ColorSpace::IlluminantA
            || space == ColorSpace::Lamp || space == ColorSpace::NarrowBand || space == ColorSpace::Emission;
    }

    Float3 spectrumXYZ(const SpectrumTable& table) noexcept
    {
        // illuminantXYZ's wavelengths; the products summed in lanes, reduced once
        constexpr auto step = raytracer::spectral::DELTA_LAMBDA / static_cast<Float>(IntegrationSteps);
        auto xs = Zero<Float8>();
        auto ys = Zero<Float8>();
        auto zs = Zero<Float8>();
        auto whites = Zero<Float8>();
        for (auto index = 0; index < IntegrationSteps; ++index)
        {
            const auto wavelengths = raytracer::spectral::wavelengthsAt(
                raytracer::spectral::LAMBDA_MIN + (static_cast<Float>(index) + Half<Float>()) * step
            );
            const auto light = raytracer::spectral::illuminantAt(raytracer::spectral::Illuminant::D65, wavelengths);
            const auto reflected = light * table.at(wavelengths);
            const auto [xBar, yBar, zBar] = raytracer::spectral::cmfAt(wavelengths);
            xs = multiplyAdd(reflected, xBar, xs);
            ys = multiplyAdd(reflected, yBar, ys);
            zs = multiplyAdd(reflected, zBar, zs);
            whites = multiplyAdd(light, yBar, whites);
        }
        const auto halves = transpose(Float4x4(
            lowerHalf(xs) + upperHalf(xs), lowerHalf(ys) + upperHalf(ys), lowerHalf(zs) + upperHalf(zs),
            lowerHalf(whites) + upperHalf(whites)
        ));
        const auto sums = (halves.soaX + halves.soaW) + (halves.soaY + halves.soaZ);
        if (!(w(sums) > Zero<Float>()))
        {
            return Zero<Float3>();
        }
        return convert<Float3>(sums / wwww(sums));
    }

    std::shared_ptr<const SpectrumTable> reflectanceSpectrumOf(const Color& color)
    {
        constexpr ASizeT Count = 41;
        constexpr auto Step = static_cast<Float>(10);
        // brighter than white (an emittance): white's spectrum's proportions, scaled
        const auto linear = max(toLinearSRGB(color), Zero<Float3>());
        const auto peak = std::max(max(linear), One<Float>());
        const auto rgb = convert<Float4>(linear / Float3(peak));
        const auto steps = Float8(
            Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
            static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        );
        auto table = SpectrumTable{{}, raytracer::spectral::LAMBDA_MIN, Step, std::vector<Float>(Count)};
        alignas(YMM_ALIGNMENT) std::array<Float, 8> block{};
        for (auto first = Zero<ASizeT>(); first < Count; first += 8)
        {
            const auto wavelengths =
                Float8(raytracer::spectral::LAMBDA_MIN + static_cast<Float>(first) * Step) + steps * Float8(Step);
            const auto upsampling = raytracer::spectral::upsamplingAt(wavelengths);
            const auto values = max(raytracer::spectral::rgbToReflectance(rgb, upsampling), Zero<Float8>());
            store(values * Float8(peak), block.data());
            std::copy_n(block.begin(), std::min<ASizeT>(8, Count - first), table.values.begin() + first);
        }
        return std::make_shared<const SpectrumTable>(std::move(table));
    }

    Float3 emissionXYZ(const SpectrumTable& table) noexcept
    {
        return bandedXYZ(emissionOf(table));
    }

    std::shared_ptr<const SpectrumTable> emissionSpectrumOf(const Color& color)
    {
        if (color.space == ColorSpace::Emission && color.spectrum)
        {
            return color.spectrum;
        }
        constexpr ASizeT Count = 81;
        constexpr ASizeT Blocks = (Count + 7) / 8;
        constexpr auto Step = static_cast<Float>(5);
        // the light: a lamp's or a band's spectrum, else an illuminant's, through a filter where the colour is one
        std::shared_ptr<const raytracer::spectral::CumulativeSpectrum> banded;
        std::shared_ptr<const SpectrumTable> filter;
        auto illuminant = ColorSpace::D65;
        switch (color.space)
        {
        case ColorSpace::Lamp: banded = raytracer::spectral::lampSpectrum(color.lamp);
            break;
        case ColorSpace::NarrowBand:
            banded = std::make_shared<const raytracer::spectral::CumulativeSpectrum>(
                raytracer::spectral::CumulativeSpectrum::narrowBand(
                    x(color.values), std::max(y(color.values), Zero<Float>())
                )
            );
            break;
        case ColorSpace::Blackbody:
        case ColorSpace::IlluminantA: illuminant = color.space;
            break;
        case ColorSpace::D65:
        case ColorSpace::Emission: break;
        case ColorSpace::Spectrum: filter = color.spectrum;
            break;
        default: filter = reflectanceSpectrumOf(color);
            break;
        }
        const auto kelvin = std::clamp(x(color.values), MinKelvin, MaxKelvin);
        const auto steps = Float8(
            Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
            static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        );
        std::array<Float8, Blocks> blocks{};
        auto peak = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < Blocks; ++index)
        {
            const auto indices = Float8(static_cast<Float>(8 * index)) + steps;
            const auto wavelengths = Float8(raytracer::spectral::LAMBDA_MIN) + indices * Float8(Step);
            const auto light =
                banded ? banded->meanAt(wavelengths, Step) : illuminantSpectrum(illuminant, kelvin, wavelengths);
            blocks[index] = max(filter ? light * filter->at(wavelengths) : light, Zero<Float8>());
            // the last block's lanes beyond the table don't count
            peak = max(peak, select(indices < Float8(static_cast<Float>(Count)), blocks[index], Zero<Float8>()));
        }
        const auto highest = max(peak);
        const auto scale = Float8(highest > Zero<Float>() ? One<Float>() / highest : One<Float>());
        auto table = SpectrumTable{{}, raytracer::spectral::LAMBDA_MIN, Step, std::vector<Float>(Count)};
        alignas(YMM_ALIGNMENT) std::array<Float, 8> block{};
        for (auto index = Zero<ASizeT>(); index < Blocks; ++index)
        {
            store(blocks[index] * scale, block.data());
            const auto first = 8 * index;
            std::copy_n(block.begin(), std::min<ASizeT>(8, Count - first), table.values.begin() + first);
        }
        return std::make_shared<const SpectrumTable>(std::move(table));
    }

    Float3 lampXYZ(const raytracer::spectral::Lamp lamp) noexcept
    {
        return bandedXYZ(*raytracer::spectral::lampSpectrum(lamp));
    }

    raytracer::spectral::Lamp nearestLamp(const Float3& xyz) noexcept
    {
        const auto target = uv(xyz);
        auto nearest = raytracer::spectral::Lamp{};
        auto distance = std::numeric_limits<Float>::infinity();
        for (auto index = Zero<ASizeT>(); index < raytracer::spectral::LampCount; ++index)
        {
            const auto lamp = static_cast<raytracer::spectral::Lamp>(index);
            const auto [u, v] = uv(lampXYZ(lamp));
            if (const auto squared = sqr(u - target[0]) + sqr(v - target[1]); squared < distance)
            {
                distance = squared;
                nearest = lamp;
            }
        }
        return nearest;
    }

    Float3 illuminantXYZ(const ColorSpace space, const Float kelvin) noexcept
    {
        const auto temperature = std::clamp(kelvin, MinKelvin, MaxKelvin);
        constexpr auto step = raytracer::spectral::DELTA_LAMBDA / static_cast<Float>(IntegrationSteps);
        auto sums = Zero<Float4>();
        for (auto index = 0; index < IntegrationSteps; ++index)
        {
            const auto wavelengths = raytracer::spectral::wavelengthsAt(
                raytracer::spectral::LAMBDA_MIN + (static_cast<Float>(index) + Half<Float>()) * step
            );
            const auto spectrum = illuminantSpectrum(space, temperature, wavelengths);
            const auto [xBar, yBar, zBar] = raytracer::spectral::cmfAt(wavelengths);
            sums += Float4(
                horizontalSum(spectrum * xBar), horizontalSum(spectrum * yBar), horizontalSum(spectrum * zBar),
                Zero<Float>()
            );
        }
        if (!(y(sums) > Zero<Float>()))
        {
            return Zero<Float3>();
        }
        return convert<Float3>(sums / yyyy(sums));
    }

    Float correlatedColorTemperature(const Float3& xyz) noexcept
    {
        // the nearest blackbody on the mired scale (1e6 / K), where equal steps look about equally apart: a coarse scan,
        // then a golden-section search around its best step
        const auto target = uv(xyz);
        const auto distance = [&target](const Float mired)
        {
            const auto [u, v] = uv(illuminantXYZ(ColorSpace::Blackbody, static_cast<Float>(1e6) / mired));
            return sqr(u - target[0]) + sqr(v - target[1]);
        };
        constexpr auto minMired = static_cast<Float>(1e6) / MaxKelvin;
        constexpr auto maxMired = static_cast<Float>(1e6) / MinKelvin;
        constexpr auto ScanSteps = 64;
        const auto scanStep = (maxMired - minMired) / static_cast<Float>(ScanSteps);
        auto best = minMired;
        auto bestDistance = distance(minMired);
        for (auto index = 1; index <= ScanSteps; ++index)
        {
            const auto mired = minMired + static_cast<Float>(index) * scanStep;
            if (const auto candidate = distance(mired); candidate < bestDistance)
            {
                best = mired;
                bestDistance = candidate;
            }
        }

        constexpr auto InverseGolden = static_cast<Float>(0.6180339887);
        auto low = std::max(minMired, best - scanStep);
        auto high = std::min(maxMired, best + scanStep);
        for (auto iteration = 0; iteration < 32; ++iteration)
        {
            const auto lower = high - InverseGolden * (high - low);
            const auto upper = low + InverseGolden * (high - low);
            if (distance(lower) < distance(upper))
            {
                high = upper;
            }
            else
            {
                low = lower;
            }
        }
        return std::clamp(static_cast<Float>(1e6) / (Half<Float>() * (low + high)), MinKelvin, MaxKelvin);
    }

    Float luminance(const Float3& linearSRGB) noexcept
    {
        return y(raytracer::color::sRGBLinearToXYZ() * convert<Float4>(linearSRGB));
    }

    Float3 toXYZ(const Color& color) noexcept
    {
        switch (color.space)
        {
        case ColorSpace::SRGB: return linearSRGBToXYZ(srgbToLinear(color.values));
        case ColorSpace::LinearSRGB: return linearSRGBToXYZ(color.values);
        case ColorSpace::XYZ: return color.values;
        case ColorSpace::XyY: return xyYToXYZ(color.values);
        case ColorSpace::HSV: return linearSRGBToXYZ(hsvToRGB(color.values));
        case ColorSpace::Blackbody:
        case ColorSpace::D65:
        case ColorSpace::IlluminantA: return illuminantXYZ(color.space, x(color.values));
        case ColorSpace::Lamp: return lampXYZ(color.lamp);
        case ColorSpace::NarrowBand: return narrowBandXYZ(x(color.values), std::max(y(color.values), Zero<Float>()));
        case ColorSpace::Spectrum: return color.spectrum ? spectrumXYZ(*color.spectrum) : Zero<Float3>();
        case ColorSpace::Emission: return color.spectrum ? emissionXYZ(*color.spectrum) : Zero<Float3>();
        }
        return Zero<Float3>();
    }

    Float3 toLinearSRGB(const Color& color) noexcept
    {
        switch (color.space)
        {
        case ColorSpace::SRGB: return srgbToLinear(color.values);
        case ColorSpace::LinearSRGB: return color.values;
        case ColorSpace::HSV: return hsvToRGB(color.values);
        default: return xyzToLinearSRGB(toXYZ(color));
        }
    }

    Color convertColor(const Color& color, const ColorSpace space)
    {
        if (color.space == space)
        {
            return color;
        }
        switch (space)
        {
        case ColorSpace::Blackbody: return Color::blackbody(correlatedColorTemperature(toXYZ(color)));
        case ColorSpace::D65:
        case ColorSpace::IlluminantA: return Color::illuminant(space);
        case ColorSpace::Lamp: return Color::ofLamp(nearestLamp(toXYZ(color)));
        case ColorSpace::NarrowBand: return narrowBandOf(toXYZ(color));
        case ColorSpace::SRGB: return {space, linearToSRGB(toLinearSRGB(color))};
        case ColorSpace::LinearSRGB: return {space, toLinearSRGB(color)};
        case ColorSpace::XYZ: return {space, toXYZ(color)};
        case ColorSpace::XyY: return {space, xyzToXyY(toXYZ(color))};
        case ColorSpace::HSV: return {space, rgbToHSV(toLinearSRGB(color))};
        case ColorSpace::Spectrum: return Color::ofSpectrum(reflectanceSpectrumOf(color));
        case ColorSpace::Emission: return Color::ofEmission(emissionSpectrumOf(color));
        }
        return color;
    }
}
