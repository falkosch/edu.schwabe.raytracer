#pragma once

#include "DaylightSun.h"
#include "raytracing/shading/LightShade.h"
#include "raytracing/shading/spectral/spectrum.h"

#include <vectorization.h>

#include <memory>
#include <span>

namespace raytracer
{
    using namespace vectorization;

    // A sky's light at one time of the day, at a context's wavelengths: what warmed a surface then (SkyCourse). The sky
    // varies linearly with the direction, so that a surface that faces up takes up what it does of the sky itself, and
    // upright ones do on average and by how much more those facing the sun get than those facing away from it (each
    // within a tenth), without the noise of its glow around the sun; the ground below the horizon is even
    struct Daylight
    {
        // The sky's radiance: this and per component of the direction; and the ground's
        spectral::Spectrum sky{spectral::Spectrum::zero()};
        spectral::Spectrum skyX{spectral::Spectrum::zero()};
        spectral::Spectrum skyY{spectral::Spectrum::zero()};
        spectral::Spectrum skyZ{spectral::Spectrum::zero()};
        spectral::Spectrum ground{spectral::Spectrum::zero()};

        // The suns at the times before and after this one, as many, which their owner holds, and the share of the way
        // from the one to the other
        std::span<const DaylightSun> suns{};
        std::span<const DaylightSun> nextSuns{};
        Float way{};

        // The clouds' shades of now, one per sun, or none; how far they have come since (in the scene's units), and how
        // much of them still counts (CloudCourse): none after a long time
        std::span<const std::shared_ptr<const LightShade>> shades{};
        Float4 carried{Zero<Float4>()};
        Float remembered{};

        // The radiance that a ray in the unit direction finds beyond the scene, without the suns
        [[nodiscard]] spectral::Spectrum radiance(const Float4& direction) const noexcept;

        // One of the suns
        [[nodiscard]] DaylightSun sun(ASizeT index) const noexcept;

        // The share of its light that the clouds let through to the point; onAverage: DaylightSun::passed
        [[nodiscard]] Float passedTo(const Float4& point, ASizeT index, Float onAverage) const noexcept;

        // The skies' light between this one's time and the other's, by the share of the way, without suns
        [[nodiscard]] Daylight towards(const Daylight& other, Float share) const noexcept;

        // Another sun's sky added
        Daylight& operator+=(const Daylight& other) noexcept;
    };
}
