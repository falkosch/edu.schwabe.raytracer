#include "raytracing/shading/heat/SkyCourse.h"
#include "../../../stdafx.h"

#include "raytracing/shading/shaders/SkyShader.h"

namespace raytracer
{
    SkyCourse::SkyCourse(
        std::vector<std::vector<sky::SkyLight>> timesIn, const Float turbidityIn,
        const std::array<double, sky::HosekWilkieBands>& groundAlbedoIn, const Float brightnessIn
    )
        : times(std::move(timesIn)), turbidity(turbidityIn), groundAlbedo(groundAlbedoIn), brightness(brightnessIn)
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
                        const auto [ofSky, itself] =
                            SkyShader::daylightAt(sun, turbidity, groundAlbedo, brightness, radiometric);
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
        return light;
    }
}
