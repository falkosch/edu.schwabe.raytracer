#include "raytracing/shading/heat/SkyCourse.h"
#include "../../../stdafx.h"

#include "raytracing/shading/shaders/SkyShader.h"
#include "raytracing/shading/sky/sunlight.h"

namespace raytracer
{
    SkyCourse::SkyCourse(
        std::vector<std::vector<sky::SkyLight>> timesIn, const std::optional<Float> turbidityIn,
        const std::array<double, sky::HosekWilkieBands>& groundAlbedoIn, const Float brightnessIn,
        CloudCourse cloudsIn
    )
        : times(std::move(timesIn)), turbidity(turbidityIn), groundAlbedo(groundAlbedoIn), brightness(brightnessIn),
          clouds(std::move(cloudsIn))
    {
        assert(!times.empty());
        assert(std::ranges::all_of(times, [&](const auto& time) { return time.size() == times.front().size(); }));
    }

    void SkyCourse::prepare(const SpectralContext& radiometric) const
    {
        std::call_once(
            prepared, [this, &radiometric]
            {
                skies.reserve(times.size());
                suns.reserve(times.size() * times.front().size());
                for (const auto& time : times)
                {
                    auto& sky = skies.emplace_back();
                    for (const auto& sun : time)
                    {
                        if (!turbidity)
                        {
                            const auto light = sky::lightWithoutAir(sun, brightness);
                            suns.push_back(DaylightSun{light.direction, radiometric.emittanceOf(light)});
                            continue;
                        }
                        auto [ofSky, itself] =
                            SkyShader::daylightAt(sun, *turbidity, groundAlbedo, brightness, radiometric);
                        const auto sine = y(itself.direction);
                        if (clouds.clouds && sine > Zero<Float>())
                        {
                            // clouds send on about half of what doesn't pass them straight, from all over the sky
                            itself.passed = clouds.clouds->meanPassed(itself.direction);
                            const auto ofSkysLight =
                                Half<Float>() + Half<Float>() * clouds.clouds->meanTransmittance();
                            const auto sentOn = Half<Float>() * (One<Float>() - itself.passed);
                            ofSky.sky = ofSky.sky * ofSkysLight
                                + itself.irradiance * (sentOn * sine * ReciprocalPi<Float>());
                            ofSky.skyX = ofSky.skyX * ofSkysLight;
                            ofSky.skyY = ofSky.skyY * ofSkysLight;
                            ofSky.skyZ = ofSky.skyZ * ofSkysLight;
                            ofSky.ground = ofSky.ground * (itself.passed + sentOn);
                        }
                        sky += ofSky;
                        suns.push_back(itself);
                    }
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
        const auto next = (index + One<ASizeT>()) % skies.size();
        auto light = skies[index].towards(skies[next], step - whole);
        const auto sunsAt = [this](const ASizeT time)
        {
            const auto perTime = times.front().size();
            return std::span(suns.data() + time * perTime, perTime);
        };
        light.suns = sunsAt(index);
        light.nextSuns = sunsAt(next);
        light.way = step - whole;
        if (!clouds.shades.empty())
        {
            const auto age = max(seconds, Zero<Float>()) / clouds.lasting;
            light.shades = clouds.shades;
            light.carried = clouds.wind * Float4(max(seconds, Zero<Float>()));
            light.remembered = std::exp(-age * age);
        }
        return light;
    }
}
