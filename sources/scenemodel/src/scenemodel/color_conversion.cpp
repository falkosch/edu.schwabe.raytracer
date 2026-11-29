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
        constexpr Float D65X = 0.3127f;
        constexpr Float D65Y = 0.3290f;

        Float4 toFloat4(const Vector3& values)
        {
            return Float4(values[0], values[1], values[2], Zero<Float>());
        }

        Vector3 toVector3(const Float4& values)
        {
            return {x(values), y(values), z(values)};
        }

        Float decode(const Float encoded)
        {
            const auto magnitude = std::abs(encoded);
            const auto linear = magnitude <= Float{0.04045f}
                                    ? magnitude / Float{12.92f}
                                    : std::pow((magnitude + Float{0.055f}) / Float{1.055f}, Float{2.4f});
            return std::copysign(linear, encoded);
        }

        Float encode(const Float linear)
        {
            const auto magnitude = std::abs(linear);
            const auto encoded = magnitude <= Float{0.0031308f}
                                     ? magnitude * Float{12.92f}
                                     : Float{1.055f} * std::pow(magnitude, One<Float>() / Float{2.4f}) - Float{0.055f};
            return std::copysign(encoded, linear);
        }

        Float8 illuminantSpectrum(const ColorSpace space, const Float kelvin, const Float8& wavelengths)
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
        std::array<Float, 2> uv(const Vector3& xyz)
        {
            const auto denominator = xyz[0] + Float{15.f} * xyz[1] + Float{3.f} * xyz[2];
            if (!(denominator > Zero<Float>()))
            {
                return {Zero<Float>(), Zero<Float>()};
            }
            return {Float{4.f} * xyz[0] / denominator, Float{6.f} * xyz[1] / denominator};
        }
    }

    Vector3 srgbToLinear(const Vector3& encoded)
    {
        return {decode(encoded[0]), decode(encoded[1]), decode(encoded[2])};
    }

    Vector3 linearToSRGB(const Vector3& linear)
    {
        return {encode(linear[0]), encode(linear[1]), encode(linear[2])};
    }

    Vector3 hsvToRGB(const Vector3& hsv)
    {
        const auto hue = hsv[0] - Float{360.f} * std::floor(hsv[0] / Float{360.f});
        const auto saturation = std::clamp(hsv[1], Zero<Float>(), One<Float>());
        const auto value = hsv[2];
        const auto sector = hue / Float{60.f};
        const auto index = std::min(static_cast<int>(std::floor(sector)), 5);
        const auto fraction = sector - static_cast<Float>(index);
        const auto p = value * (One<Float>() - saturation);
        const auto q = value * (One<Float>() - saturation * fraction);
        const auto t = value * (One<Float>() - saturation * (One<Float>() - fraction));
        switch (index)
        {
        case 0: return {value, t, p};
        case 1: return {q, value, p};
        case 2: return {p, value, t};
        case 3: return {p, q, value};
        case 4: return {t, p, value};
        default: return {value, p, q};
        }
    }

    Vector3 rgbToHSV(const Vector3& rgb)
    {
        const auto [red, green, blue] = rgb;
        const auto maximum = std::max({red, green, blue});
        const auto minimum = std::min({red, green, blue});
        const auto delta = maximum - minimum;
        const auto saturation = maximum > Zero<Float>() ? delta / maximum : Zero<Float>();
        auto hue = Zero<Float>();
        if (delta > Zero<Float>())
        {
            if (maximum == red)
            {
                hue = Float{60.f} * std::fmod((green - blue) / delta, Float{6.f});
            }
            else if (maximum == green)
            {
                hue = Float{60.f} * ((blue - red) / delta + Float{2.f});
            }
            else
            {
                hue = Float{60.f} * ((red - green) / delta + Float{4.f});
            }
            if (hue < Zero<Float>())
            {
                hue += Float{360.f};
            }
        }
        return {hue, saturation, maximum};
    }

    Vector3 linearSRGBToXYZ(const Vector3& rgb)
    {
        return toVector3(raytracer::color::sRGBLinearToXYZ() * toFloat4(rgb));
    }

    Vector3 xyzToLinearSRGB(const Vector3& xyz)
    {
        return toVector3(raytracer::color::XYZToSRGBLinear() * toFloat4(xyz));
    }

    Vector3 xyzToXyY(const Vector3& xyz)
    {
        const auto sum = xyz[0] + xyz[1] + xyz[2];
        if (!(sum > Zero<Float>()))
        {
            return {D65X, D65Y, Zero<Float>()};
        }
        return {xyz[0] / sum, xyz[1] / sum, xyz[1]};
    }

    Vector3 xyYToXYZ(const Vector3& xyY)
    {
        const auto [chromaX, chromaY, luminanceY] = xyY;
        if (!(chromaY > Zero<Float>()))
        {
            return {Zero<Float>(), Zero<Float>(), Zero<Float>()};
        }
        return {chromaX * luminanceY / chromaY, luminanceY, (One<Float>() - chromaX - chromaY) * luminanceY / chromaY};
    }

    bool isSpectral(const ColorSpace space)
    {
        return space == ColorSpace::Blackbody || space == ColorSpace::D65 || space == ColorSpace::IlluminantA;
    }

    Vector3 illuminantXYZ(const ColorSpace space, const Float kelvin)
    {
        const auto temperature = std::clamp(kelvin, MinKelvin, MaxKelvin);
        const auto step = raytracer::spectral::DELTA_LAMBDA / static_cast<Float>(IntegrationSteps);
        auto sums = Zero<Float4>();
        for (auto index = 0; index < IntegrationSteps; ++index)
        {
            const auto wavelengths = raytracer::spectral::wavelengthsAt(
                raytracer::spectral::LAMBDA_MIN + (static_cast<Float>(index) + Half<Float>()) * step
            );
            const auto spectrum = illuminantSpectrum(space, temperature, wavelengths);
            const auto cmf = raytracer::spectral::cmfAt(wavelengths);
            sums += Float4(
                horizontalSum(spectrum * cmf.xBar), horizontalSum(spectrum * cmf.yBar),
                horizontalSum(spectrum * cmf.zBar), Zero<Float>()
            );
        }
        if (!(y(sums) > Zero<Float>()))
        {
            return {Zero<Float>(), Zero<Float>(), Zero<Float>()};
        }
        return toVector3(sums / yyyy(sums));
    }

    Float correlatedColorTemperature(const Vector3& xyz)
    {
        // the nearest blackbody on the mired scale (1e6 / K), where equal steps look about equally apart: a coarse scan,
        // then a golden-section search around its best step
        const auto target = uv(xyz);
        const auto distance = [&target](const Float mired)
        {
            const auto [u, v] = uv(illuminantXYZ(ColorSpace::Blackbody, Float{1e6f} / mired));
            return sqr(u - target[0]) + sqr(v - target[1]);
        };
        const auto minMired = Float{1e6f} / MaxKelvin;
        const auto maxMired = Float{1e6f} / MinKelvin;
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

        constexpr auto InverseGolden = Float{0.6180339887f};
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
        return std::clamp(Float{1e6f} / (Half<Float>() * (low + high)), MinKelvin, MaxKelvin);
    }

    Float luminance(const Vector3& linearSRGB)
    {
        return y(raytracer::color::sRGBLinearToXYZ() * toFloat4(linearSRGB));
    }

    Vector3 toXYZ(const Color& color)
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
        case ColorSpace::IlluminantA: return illuminantXYZ(color.space, color.values[0]);
        }
        return {Zero<Float>(), Zero<Float>(), Zero<Float>()};
    }

    Vector3 toLinearSRGB(const Color& color)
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
        case ColorSpace::SRGB: return {space, linearToSRGB(toLinearSRGB(color))};
        case ColorSpace::LinearSRGB: return {space, toLinearSRGB(color)};
        case ColorSpace::XYZ: return {space, toXYZ(color)};
        case ColorSpace::XyY: return {space, xyzToXyY(toXYZ(color))};
        case ColorSpace::HSV: return {space, rgbToHSV(toLinearSRGB(color))};
        }
        return color;
    }
}
