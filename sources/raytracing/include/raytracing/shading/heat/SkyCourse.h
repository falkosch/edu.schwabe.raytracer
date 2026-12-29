#pragma once

#include "Daylight.h"
#include "raytracing/shading/sky/HosekWilkieSky.h"

#include <vectorization.h>

#include <array>
#include <memory>
#include <mutex>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct SpectralContext;

    // A sky's way over the last day, which what follows its light late is warmed by (HeatConduction): the sun's places,
    // evenly over 24 hours, the first now, each of the others that much earlier. The day before was like it. The skies
    // are worked out when a thermal camera asks for them first: the others never do
    class SkyCourse
    {
    public:
        // The seconds of a day
        static constexpr auto Day = static_cast<Float>(86400);

        // places: the sun's elevations and azimuths as SkyShader takes them (x, y; radians), one at least; the
        // turbidity, the ground's albedo and the brightness are the shader's, the sun's light per the Sun's its
        // SkyLight's
        SkyCourse(
            std::vector<Float2> places, Float turbidity, const std::array<double, sky::HosekWilkieBands>& groundAlbedo,
            Float brightness, std::shared_ptr<const spectral::TabulatedSpectrum> perSunlight = nullptr
        );

        // The skies' light at the wavelengths of the radiometer's context (the first one that asks: all have the same)
        void prepare(const SpectralContext& radiometric) const;

        // The light the seconds ago (0 or more; days ago the same hours'). prepare comes first
        [[nodiscard]] Daylight ago(Float seconds) const noexcept;

    private:
        std::vector<Float2> places;
        Float turbidity;
        std::array<double, sky::HosekWilkieBands> groundAlbedo;
        Float brightness;
        std::shared_ptr<const spectral::TabulatedSpectrum> perSunlight;
        mutable std::once_flag prepared;
        mutable std::vector<Daylight, AlignedAllocator<Daylight>> skies;
    };
}
