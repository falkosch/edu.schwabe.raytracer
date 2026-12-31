#pragma once

#include "../BackgroundQuery.h"
#include "CelestialBody.h"
#include "PlacedStars.h"

#include <vectorization.h>

#include <bit>
#include <limits>
#include <optional>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // What stands in the sky beyond the air: stars, and moons and planets before them. The suns aren't among them:
    // they are directional lights that show their discs. Rays that gather light for a surface find the stars' glow
    // alone, the moons light it as directional lights too
    class Heavens
    {
        // 8 bodies: where they stand, the sine of their radii and how far they reach in these
        struct Block
        {
            Float3x8 directions;
            Float8 sines;
            Float8 reaches;
        };

        std::optional<PlacedStars> stars;
        std::vector<CelestialBody> bodies;
        std::vector<Block, AlignedAllocator<Block>> blocks;
        Float brightness;

    public:
        Heavens() noexcept;
        // bodies: the nearest first; brightness: the factor of their light (the stars have theirs)
        explicit Heavens(
            std::optional<PlacedStars> stars, std::vector<CelestialBody> bodies = {}, Float brightness = One<Float>()
        );

        [[nodiscard]] bool empty() const noexcept;

        [[nodiscard]] const std::optional<PlacedStars>& getStars() const noexcept;
        [[nodiscard]] const std::vector<CelestialBody>& getBodies() const noexcept;

        // The function called with the bodies that a ray may meet, the nearest first, until it returns false
        template <typename Function>
        void forEachNear(const Float4& direction, Float spread, const Function& function) const noexcept;

        // The radiance in the query's direction, without the air before it
        [[nodiscard]] Float8 radiance(const BackgroundQuery& query) const noexcept;

        // The share of the light from the distance (CelestialBody::getDistance) that passes the bodies before it
        [[nodiscard]] Float passes(
            const Float4& direction, Float spread, Float distance = std::numeric_limits<Float>::infinity()
        ) const noexcept;
    };

    template <typename Function>
    void Heavens::forEachNear(const Float4& direction, const Float spread, const Function& function) const noexcept
    {
        const auto towards = Float3x8(Float8(x(direction)), Float8(y(direction)), Float8(z(direction)));
        for (auto first = Zero<ASizeT>(); first < blocks.size(); ++first)
        {
            const auto& block = blocks[first];
            // the chord between the unit directions: at most sqrt 2 times the sine of their angle, up to 90 degrees
            const auto between = towards - block.directions;
            const auto limit = multiplyAdd(block.reaches, max(block.sines, Float8(spread)), Float8(spread));
            auto met = static_cast<unsigned>(isNegative(dot(between, between) <= Two<Float8>() * limit * limit));
            for (; met; met &= met - 1)
            {
                const auto index = first * Float8::SIZE + static_cast<ASizeT>(std::countr_zero(met));
                if (index >= bodies.size() || !function(bodies[index]))
                {
                    return;
                }
            }
        }
    }
}
