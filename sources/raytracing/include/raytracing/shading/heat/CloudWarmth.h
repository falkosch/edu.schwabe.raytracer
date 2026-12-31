#pragma once

#include "raytracing/shading/sky/clouds/CloudCover.h"
#include "raytracing/shading/sky/clouds/Clouds.h"

#include <vectorization.h>

#include <memory>
#include <mutex>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A sky's clouds as a thermal camera sees them (HeatContext::backgroundExcess). Its own rays march through them;
    // those that gather what a surface gets back from the sky read a map of its upper half, which is worked out when
    // a thermal camera asks first: the others never do
    class CloudWarmth
    {
    public:
        static constexpr ASizeT Resolution = 128;

        explicit CloudWarmth(std::shared_ptr<const sky::Clouds> clouds);

        // Before the first rays
        void prepare() const;

        // Along a way, by a ray of the angle (radians); gathers: by the map, whose rays start at the ground (prepare
        // comes first)
        [[nodiscard]] sky::CloudCover cover(const sky::AirPath& path, Float spread, bool gathers) const noexcept;

    private:
        std::shared_ptr<const sky::Clouds> clouds;
        mutable std::once_flag prepared;
        // (the share, and the height times it, which varies linearly between texels)
        mutable std::vector<sky::CloudCover> texels;
    };
}
