#include "scenemodel/lamp_heat.h"
#include "../stdafx.h"

#include "scenemodel/light_compilation.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/SpotLightGeometry.h>
#include <raytracing/shading/heat/radiometer.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/blackbody_share.h>
#include <raytracing/shading/spectral/wavelengths.h>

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
        return (kelvin ? raytracer::spectral::blackbodyShare(*kelvin, raytracer::radiometer()->getRange())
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
            return {(One<Float>() - FilamentRadiates) * power,
                    std::max(FilamentRadiates * power / measured, One<Float>())};
        }
        const auto light = wattsOfLight(color, unit);
        return {std::max(power - light, Zero<Float>()), light / measured};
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

    Float lampPower(const LightModel& light, const Float area)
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
        return directions * std::max(light.brightness, Zero<Float>())
            * lampHeat(light.color, light.efficacy).bodyWattsPerLumen / area;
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
