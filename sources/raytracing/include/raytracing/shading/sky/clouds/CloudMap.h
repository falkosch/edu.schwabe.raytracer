#pragma once

#include "../HosekWilkieSky.h"
#include "Clouds.h"

#include <vectorization.h>

#include <functional>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // A clouded sky once for all rays that gather its light (shadow rays, diffuse and glossy ones, the fog's): its
    // radiance over the upper half of the sky, averaged over each texel, linear between them. The hemisphere as a
    // square (octahedral)
    class CloudMap
    {
    public:
        static constexpr ASizeT Resolution = 128;

        using BandBlocks = HosekWilkieSky::BandBlocks;

        // What a texel holds: the radiance of the sky and its clouds, the clouds' share of its luminance, and the
        // share of the light from beyond the air that passes the clouds
        struct Radiance
        {
            BandBlocks bands;
            Float ofClouds;
            Float transmittance;
        };

        // clearSky: the radiance of the sky without clouds towards a unit direction (called by several threads at once)
        CloudMap(const Clouds& clouds, const std::function<BandBlocks(const Float4&)>& clearSky);

        // Towards a unit direction, one below the horizon as at it
        [[nodiscard]] Radiance at(const Float4& direction) const noexcept;

        // The radiance times the solid angle, summed over the upper half of the sky, and the irradiance on a surface
        // facing up
        [[nodiscard]] const BandBlocks& sum() const noexcept;
        [[nodiscard]] const BandBlocks& irradiance() const noexcept;

    private:
        // (the last two lanes the two shares)
        std::vector<BandBlocks, AlignedAllocator<BandBlocks>> texels;
        BandBlocks whole{Zero<Float8>(), Zero<Float8>()};
        BandBlocks facingUp{Zero<Float8>(), Zero<Float8>()};
    };
}
