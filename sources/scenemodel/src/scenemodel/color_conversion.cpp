#include "scenemodel/color_conversion.h"
#include "../stdafx.h"

#include <raytracing/shading/color/primaries.h>
#include <raytracing/shading/spectral/blackbody.h>
#include <raytracing/shading/spectral/cmf.h>
#include <raytracing/shading/spectral/illuminants.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <algorithm>
#include <cmath>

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
        return space == ColorSpace::Blackbody || space == ColorSpace::D65 || space == ColorSpace::IlluminantA;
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

    Color convertColor(const Color& color, const ColorSpace space) noexcept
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
        case ColorSpace::SRGB: return {space, linearToSRGB(toLinearSRGB(color))};
        case ColorSpace::LinearSRGB: return {space, toLinearSRGB(color)};
        case ColorSpace::XYZ: return {space, toXYZ(color)};
        case ColorSpace::XyY: return {space, xyzToXyY(toXYZ(color))};
        case ColorSpace::HSV: return {space, rgbToHSV(toLinearSRGB(color))};
        }
        return color;
    }
}
