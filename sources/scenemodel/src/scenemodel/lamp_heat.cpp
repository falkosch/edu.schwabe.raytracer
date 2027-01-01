#include "scenemodel/lamp_heat.h"
#include "../stdafx.h"

#include "scenemodel/color_conversion.h"
#include "scenemodel/light_compilation.h"
#include "scenemodel/spectrum_compilation.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightSurface.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/SpotLightGeometry.h>
#include <raytracing/shading/heat/radiometer.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/blackbody_share.h>
#include <raytracing/shading/spectral/wavelengths.h>
#include <shading.h>

#include <algorithm>

namespace scenemodel
{
    namespace
    {
        using raytracer::spectral::Lamp;

        // Of a filament's power 19 % goes into the bulb and the air, the rest it radiates (the US Department of
        // Energy's "Thermal Management of White LEDs", as the shares of the gas discharges below)
        constexpr auto FilamentRadiates = static_cast<Float>(0.81);

        // An LED's share of light: a quarter in 2007 (the same source), a third to a half today
        constexpr auto LedLight = static_cast<Float>(0.35);

        // The watts that light of the spectrum, of the luminance 1, has within the range per lumen
        [[nodiscard]] Float wattsWithin(
            const raytracer::LightInfo& unit, const raytracer::spectral::WavelengthRange& range
        )
        {
            const auto wavelengths = raytracer::spectral::wavelengthsAt(range.heroAt(Half<Float>()), range);
            const auto power = raytracer::sampleEmitter(unit, wavelengths, range.step(), range);
            constexpr auto Lanes = static_cast<Float>(raytracer::spectral::SPECTRAL_SAMPLES);
            return std::max(horizontalSum(power.data), Zero<Float>()) / Lanes * raytracer::wattsPerLux() * range.width
                / raytracer::radiometer()->getRange().width;
        }

        [[nodiscard]] Float wattsMeasured(const raytracer::LightInfo& unit)
        {
            return wattsWithin(unit, raytracer::radiometer()->getRange());
        }

        [[nodiscard]] std::optional<Float> filamentKelvin(const Color& color) noexcept
        {
            constexpr auto IlluminantAKelvin = static_cast<Float>(2856);
            switch (color.space)
            {
            case ColorSpace::Blackbody: return std::max(x(color.values), One<Float>());
            case ColorSpace::IlluminantA: return IlluminantAKelvin;
            default: return std::nullopt;
            }
        }

        // The share of a lamp's power that leaves it as light
        [[nodiscard]] Float lightShare(const Color& color) noexcept
        {
            if (color.space != ColorSpace::Lamp)
            {
                return LedLight;
            }
            const auto lamp = color.lamp;
            if (lamp >= Lamp::F1 && lamp <= Lamp::FL3_15)
            {
                return static_cast<Float>(0.21);
            }
            switch (lamp)
            {
            case Lamp::Sodium: return static_cast<Float>(0.35);
            case Lamp::Mercury: return static_cast<Float>(0.15);
            case Lamp::Neon: return static_cast<Float>(0.1);
            // high pressure sodium, and metal halide
            case Lamp::HP1:
            case Lamp::HP2: return static_cast<Float>(0.3);
            case Lamp::HP3:
            case Lamp::HP4:
            case Lamp::HP5: return static_cast<Float>(0.27);
            default: return LedLight;
            }
        }

        // The watts per lumen that a lamp which is no filament sends as light. The spectra of colours that are picked
        // or are daylight's go on beyond the visible, an LED of that colour doesn't
        [[nodiscard]] Float wattsOfLight(const Color& color, const raytracer::LightInfo& unit)
        {
            switch (color.space)
            {
            case ColorSpace::Lamp:
            case ColorSpace::NarrowBand:
            case ColorSpace::Emission: return wattsMeasured(unit);
            default: return wattsWithin(unit, raytracer::spectral::WavelengthRange());
            }
        }
    }

    Float lampEfficacy(const Color& color)
    {
        const auto unit = coloredLight(color, One<Float>());
        const auto kelvin = filamentKelvin(color);
        const auto watts = kelvin ? wattsMeasured(unit) : wattsOfLight(color, unit);
        if (!(watts > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // (a filament's light per watt it radiates in all, of which its power has a share: lampHeat takes the
        // efficacy per watt of the lamp's power, and by the radiated watt's it radiated 19 % less than Planck's law
        // gives for its light)
        return (kelvin ? FilamentRadiates
                           * raytracer::spectral::blackbodyShare(*kelvin, raytracer::radiometer()->getRange())
                       : lightShare(color)) / watts;
    }

    LampHeat lampHeat(const Color& color, const std::optional<Float> efficacy)
    {
        const auto lumensPerWatt = efficacy.value_or(lampEfficacy(color));
        const auto unit = coloredLight(color, One<Float>());
        const auto measured = wattsMeasured(unit);
        if (!(lumensPerWatt > Zero<Float>()) || !(measured > Zero<Float>()))
        {
            return {};
        }
        const auto power = One<Float>() / lumensPerWatt;
        if (filamentKelvin(color))
        {
            // (one more efficient than its light allows radiates that alone)
            const auto radiated = std::max(FilamentRadiates * power, measured);
            return {(One<Float>() - FilamentRadiates) * power, radiated / measured, radiated};
        }
        const auto light = wattsOfLight(color, unit);
        return {std::max(power - light, Zero<Float>()), light / measured, light};
    }

    Float sunInfrared(const Color& color)
    {
        if (color.space == ColorSpace::Blackbody)
        {
            const auto share = raytracer::spectral::blackbodyShare(
                x(color.values), raytracer::radiometer()->getRange()
            );
            return share > Zero<Float>() ? One<Float>() / share : One<Float>();
        }
        return raytracer::LightInfo::SunInfrared;
    }

    namespace
    {
        // What a gel lets through of the light's radiation: the radiometer's reading of the light through it per that
        // of the light alone, as the render takes both (SpectralContext::emittanceOf)
        [[nodiscard]] Float throughGel(const LightModel& light)
        {
            if (!light.gel)
            {
                return One<Float>();
            }
            const auto meter = raytracer::radiometer();
            const auto& range = meter->getRange();
            const raytracer::SpectralContext context(range.heroAt(Half<Float>()), range.step(), meter.get());
            auto unit = coloredLight(light.color, One<Float>());
            const auto bare = horizontalSum(context.emittanceOf(unit).data);
            unit.gel = gelTransmission(light);
            if (light.gel->space == ColorSpace::Spectrum && light.gel->spectrum)
            {
                unit.gelSpectrum = reflectanceSpectrum(*light.gel->spectrum);
            }
            const auto through = horizontalSum(context.emittanceOf(unit).data);
            return bare > Zero<Float>() ? std::clamp(through / bare, Zero<Float>(), One<Float>()) : One<Float>();
        }

        // The shares of a Lambertian emitter's light that go through an opening the distance in front of it, without
        // and with a honeycomb of the slope in it (x, y): from points all over the emitter into directions by the
        // cosine. Without an opening (null): all of it, and what the honeycomb lets pass
        [[nodiscard]] Float2 throughOpening(const raytracer::SpotLightGeometry* const spot, const Float slope) noexcept
        {
            constexpr ASizeT Samples = 2048;
            constexpr UInt_32 Seed = 0x51a7u;
            constexpr ASizeT Dimensions = 4;
            const auto disc = [](const raytracer::SpotShape shape) { return shape == raytracer::SpotShape::Disc; };
            alignas(YMM_ALIGNMENT) std::array<std::array<Float, Float8::SIZE>, Dimensions> numbers{};
            auto passed = Zero<Float8>();
            auto filtered = Zero<Float8>();
            for (auto first = Zero<ASizeT>(); first < Samples; first += Float8::SIZE)
            {
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    const auto point = shading::scrambledSobolPoint(Seed, first + lane);
                    for (auto dimension = Zero<ASizeT>(); dimension < Dimensions; ++dimension)
                    {
                        numbers[dimension][lane] = point[dimension];
                    }
                }
                // the direction by the cosine: its slopes along the sides
                const auto sine = sqrt(Float8(numbers[0].data()));
                Float8 turnSine, turnCosine;
                sincos(Float8(numbers[1].data()) * (Two<Float8>() * Pi<Float8>()), turnSine, turnCosine);
                const auto perDepth = sine / sqrt(max(One<Float8>() - sine * sine, Epsilon<Float8>()));
                const auto slopeU = perDepth * turnCosine;
                const auto slopeV = perDepth * turnSine;
                auto through = One<Float8>();
                if (spot)
                {
                    // the emitter's point (a point emitter's sizes are 0) and where its ray meets the shutter's plane
                    const auto unitU = Two<Float8>() * Float8(numbers[2].data()) - One<Float8>();
                    const auto unitV = Two<Float8>() * Float8(numbers[3].data()) - One<Float8>();
                    Float8 aroundSine, aroundCosine;
                    sincos(unitV * Pi<Float8>(), aroundSine, aroundCosine);
                    const auto radius = Float8(x(spot->emitterHalfSize)) * sqrt(Float8(numbers[2].data()));
                    // (no mask of 8 lanes comes from a bool)
                    const auto round =
                        Float8(disc(spot->emitterShape) ? One<Float>() : Zero<Float>()) > Zero<Float8>();
                    const auto fromU = select(round, radius * aroundCosine, Float8(x(spot->emitterHalfSize)) * unitU);
                    const auto fromV = select(round, radius * aroundSine, Float8(y(spot->emitterHalfSize)) * unitV);
                    const auto atU = multiplyAdd(slopeU, Float8(spot->length), fromU);
                    const auto atV = multiplyAdd(slopeV, Float8(spot->length), fromV);
                    const auto reach = Float8(x(spot->shutterHalfSize));
                    const auto within = disc(spot->shutterShape)
                                            ? atU * atU + atV * atV <= reach * reach
                                            : (abs(atU) <= reach) & (abs(atV) <= Float8(y(spot->shutterHalfSize)));
                    through = select(within, One<Float8>(), Zero<Float8>());
                }
                passed += through;
                filtered += through * max(One<Float8>() - Float8(slope) * abs(slopeU), Zero<Float8>())
                    * max(One<Float8>() - Float8(slope) * abs(slopeV), Zero<Float8>());
            }
            return Float2(horizontalSum(passed), horizontalSum(filtered)) / Float2(static_cast<Float>(Samples));
        }
    }

    Float fixtureShare(const LightModel& light, const raytracer::LightInfo* const compiled)
    {
        auto leaving = throughGel(light);
        if (compiled && compiled->spot)
        {
            const auto& spot = *compiled->spot;
            const auto shares = throughOpening(&spot, spot.honeycombSlope);
            const auto lining = spot.hasReflector()
                                    ? std::clamp(
                                        luminance(convert<Float3>(spot.hullReflectance)), Zero<Float>(), One<Float>()
                                    )
                                    : Zero<Float>();
            // (the honeycomb takes of the mirrored light as of the rest)
            const auto straight = x(shares);
            const auto honeycomb = straight > Zero<Float>() ? y(shares) / straight : One<Float>();
            leaving *= (straight + (One<Float>() - straight) * lining) * honeycomb;
        }
        else if (compiled && compiled->surface && compiled->surface->honeycombSlope > Zero<Float>())
        {
            leaving *= y(throughOpening(nullptr, compiled->surface->honeycombSlope));
        }
        return One<Float>() - leaving;
    }

    Float lampPower(const LightModel& light, const Float area, const raytracer::LightInfo* const compiled)
    {
        if (!(area > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // its lumens per lux of a white surface at the distance 1, which shows white: a point light's in all
        // directions, a flat emitter's into the half in front of it
        const auto directions = light.type == LightType::Spot || light.type == LightType::Photometric
                                    ? Pi<Float>()
                                    : static_cast<Float>(4) * Pi<Float>();
        const auto heat = lampHeat(light.color, light.efficacy);
        return directions * std::max(light.brightness, Zero<Float>())
            * (heat.bodyWattsPerLumen + heat.radiatedWattsPerLumen * fixtureShare(light, compiled)) / area;
    }

    Float hullArea(const raytracer::SpotLightGeometry& spot) noexcept
    {
        // as a cone's between discs of the outlines' areas
        const auto areas = max(
            Float4(spot.emitterArea(), spot.shutterArea(), Zero<Float>(), Zero<Float>()), Zero<Float4>()
        );
        const auto radii = sqrt(areas / Pi<Float4>());
        const auto wider = x(radii) - y(radii);
        const auto side = std::sqrt(spot.length * spot.length + wider * wider);
        return x(areas) + y(areas) + Pi<Float>() * (x(radii) + y(radii)) * side;
    }
}
