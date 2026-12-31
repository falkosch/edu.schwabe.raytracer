#include "raytracing/geometry/forms/landscape/settle_plants.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/landscape/PitProfile.h"
#include "raytracing/geometry/forms/landscape/PlantGrid.h"

#include <vector>

namespace raytracer
{
    void settlePlants(const std::span<const GroundPit> pits, const Float2& size, const std::span<PlantPlace> places)
    {
        PlantGrid middles(size, pits.size());
        std::vector<PitProfile> profiles;
        auto farthest = Zero<Float>();
        for (const auto& pit : pits)
        {
            const auto& profile = profiles.emplace_back(pit);
            middles.add(x(profile.getMiddle()), y(profile.getMiddle()));
            farthest = max(farthest, profile.getReach());
        }
        for (auto& plant : places)
        {
            const auto atX = x(plant.position);
            const auto atZ = z(plant.position);
            if (!middles.anyNearer(atX, atZ, farthest))
            {
                continue;
            }
            auto down = Zero<Float>();
            auto up = Zero<Float>();
            auto tore = false;
            for (auto index = Zero<ASizeT>(); index < pits.size(); ++index)
            {
                tore = tore || allTrue(pits[index].foot == Float2(atX, atZ));
                const auto shift = x1(profiles[index].shift(Float8(atX), Float8(atZ)));
                down = min(down, shift);
                up = max(up, shift);
            }
            if (!tore)
            {
                plant.position += OneY<Float4>() * Float4(down + up);
            }
        }
    }
}
