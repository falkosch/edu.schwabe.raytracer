#include "raytracing/shading/heat/SkyCourse.h"
#include "../../../stdafx.h"

#include "raytracing/shading/shaders/SkyShader.h"

namespace raytracer
{
    SkyCourse::SkyCourse(
        std::vector<Float2> placesIn, const Float turbidityIn,
        const std::array<double, sky::HosekWilkieBands>& groundAlbedoIn, const Float brightnessIn,
        std::shared_ptr<const spectral::TabulatedSpectrum> perSunlightIn
    )
        : places(std::move(placesIn)), turbidity(turbidityIn), groundAlbedo(groundAlbedoIn), brightness(brightnessIn),
          perSunlight(std::move(perSunlightIn))
    {
        assert(!places.empty());
    }

    void SkyCourse::prepare(const SpectralContext& radiometric) const
    {
        std::call_once(
            prepared, [this, &radiometric]
            {
                skies.reserve(places.size());
                for (const auto& place : places)
                {
                    const auto sun = sky::SkyLight{
                        x(place), y(place), static_cast<Float>(sky::HosekWilkieSky::SolarRadius), perSunlight
                    };
                    skies.push_back(SkyShader::daylightAt(sun, turbidity, groundAlbedo, brightness, radiometric));
                }
            }
        );
    }

    Daylight SkyCourse::ago(const Float seconds) const noexcept
    {
        assert(!skies.empty());
        const auto count = static_cast<Float>(skies.size());
        const auto days = max(seconds, Zero<Float>()) / Day;
        const auto step = (days - std::floor(days)) * count;
        const auto whole = min(std::floor(step), count - One<Float>());
        const auto index = static_cast<ASizeT>(whole);
        return skies[index].towards(skies[(index + One<ASizeT>()) % skies.size()], step - whole);
    }
}
