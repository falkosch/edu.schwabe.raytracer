#pragma once

#include "CloudCourse.h"
#include "Daylight.h"
#include "DaylightSun.h"
#include "raytracing/shading/sky/HosekWilkieSky.h"
#include "raytracing/shading/sky/SkyLight.h"

#include <vectorization.h>

#include <array>
#include <mutex>
#include <optional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct SpectralContext;

    // A sky's way over the last day, which what follows its light late is warmed by (HeatConduction): where its suns
    // stood, evenly over 24 hours, the first now, each of the others that much earlier. The day before was like it. The
    // skies are worked out when a thermal camera asks for them first: the others never do
    class SkyCourse
    {
    public:
        // The seconds of a day
        static constexpr auto Day = static_cast<Float>(86400);

        // times: the suns at each time, one time at least, as many suns (or none) at all of them, as SkyShader takes
        // them; the turbidity, the ground's albedo and the brightness are the shader's. No turbidity: no air, the suns
        // alone (sky::lightWithoutAir). clouds: those before the sky; none without any
        SkyCourse(
            std::vector<std::vector<sky::SkyLight>> times, std::optional<Float> turbidity,
            const std::array<double, sky::HosekWilkieBands>& groundAlbedo, Float brightness, CloudCourse clouds = {}
        );

        // The skies' light at the wavelengths of the radiometer's context (the first one that asks: all have the same)
        void prepare(const SpectralContext& radiometric) const;

        // The light the seconds ago (0 or more; days ago the same hours'), its suns this one's. prepare comes first
        [[nodiscard]] Daylight ago(Float seconds) const noexcept;

    private:
        std::vector<std::vector<sky::SkyLight>> times;
        std::optional<Float> turbidity;
        std::array<double, sky::HosekWilkieBands> groundAlbedo;
        Float brightness;
        CloudCourse clouds;
        mutable std::once_flag prepared;
        // Per time, and the suns of all of them, one time's after the other
        mutable std::vector<Daylight, AlignedAllocator<Daylight>> skies;
        mutable std::vector<DaylightSun, AlignedAllocator<DaylightSun>> suns;
    };
}
