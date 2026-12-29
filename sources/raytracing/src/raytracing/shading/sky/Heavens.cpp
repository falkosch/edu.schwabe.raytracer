#include "raytracing/shading/sky/Heavens.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

#include <bit>

namespace raytracer::sky
{
    Heavens::Heavens() noexcept : brightness(One<Float>()) {}

    Heavens::Heavens(
        std::optional<PlacedStars> starsIn, std::vector<CelestialBody> bodiesIn, const Float brightnessIn
    )
        : stars(std::move(starsIn)), bodies(std::move(bodiesIn)),
          blocks((bodies.size() + Float8::SIZE - One<ASizeT>()) / Float8::SIZE), brightness(brightnessIn)
    {
        for (auto index = Zero<ASizeT>(); index < blocks.size() * Float8::SIZE; ++index)
        {
            // (the lanes beyond the last body repeat it: they aren't asked)
            const auto& body = bodies[min(index, bodies.size() - One<ASizeT>())];
            auto& block = blocks[index / Float8::SIZE];
            const auto lane = index % Float8::SIZE;
            block.directions.soaX[lane] = x(body.getDirection());
            block.directions.soaY[lane] = y(body.getDirection());
            block.directions.soaZ[lane] = z(body.getDirection());
            block.sines[lane] = body.getSine();
            block.reaches[lane] = body.getReach();
        }
    }

    bool Heavens::empty() const noexcept
    {
        return !stars && bodies.empty();
    }

    const std::optional<PlacedStars>& Heavens::getStars() const noexcept
    {
        return stars;
    }

    const std::vector<CelestialBody>& Heavens::getBodies() const noexcept
    {
        return bodies;
    }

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

    Float8 Heavens::radiance(const BackgroundQuery& query) const noexcept
    {
        auto light = Zero<Float8>();
        auto passed = One<Float>();
        if (!query.gathersLight)
        {
            const auto& context = query.spectralContext;
            forEachNear(query.direction, query.spread, [&](const CelestialBody& body)
            {
                const auto view = body.view(query.direction, query.spread, context.wavelengths, context.upsampling);
                light += view.radiance * Float8(passed * brightness);
                passed *= view.passed;
                return passed > Zero<Float>();
            });
        }
        return stars && passed > Zero<Float>() ? multiplyAdd(stars->radiance(query), Float8(passed), light) : light;
    }

    Float Heavens::passes(const Float4& direction, const Float spread, const Float distance) const noexcept
    {
        auto passed = One<Float>();
        forEachNear(direction, spread, [&](const CelestialBody& body)
        {
            if (!(body.getDistance() < distance))
            {
                return false;
            }
            passed *= body.passes(direction, spread);
            return passed > Zero<Float>();
        });
        return passed;
    }
}
