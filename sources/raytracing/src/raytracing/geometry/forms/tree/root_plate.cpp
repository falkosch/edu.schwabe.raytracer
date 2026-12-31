#include "raytracing/geometry/forms/tree/root_plate.h"
#include "../../../../stdafx.h"

#include "raytracing/common/lane_random.h"

#include <shading/sampling.h>

#include <array>
#include <vector>

namespace raytracer
{
    namespace
    {
        // The seeds and uses of their random numbers
        constexpr UInt_32 RootsUse = 0x20u;
        constexpr UInt_32 TurnUse = 0x1u;
        constexpr UInt_32 LengthUse = 0x2u;
        constexpr UInt_32 DepthUse = 0x3u;
        constexpr UInt_32 ThicknessUse = 0x4u;
        constexpr UInt_32 BendUse = 0x5u;

        constexpr UInt_32 Roots = 24;
        constexpr UInt_32 RootSegments = 6;
        constexpr UInt_32 RootSides = 6;
        // Every fourth goes down
        constexpr UInt_32 Sinkers = 4;

        constexpr UInt_32 EarthSides = 32;
        // The outline of the earth from the ground down: its radius and depth, as shares of the plate's
        constexpr std::array EarthRadii{0.74, 0.86, 0.85, 0.74, 0.56, 0.3, 0.0};
        constexpr std::array EarthDepths{-0.05, 0.12, 0.35, 0.62, 0.86, 1.02, 1.08};
        // How much of it is left on the roots of a fully rotten tree
        constexpr auto LeastEarth = static_cast<Float>(0.35);

        // The stems moved as the tree fell
        [[nodiscard]] TreeStems fallen(const TreeStems& stems, const FallMotions& motions)
        {
            std::vector<StemPart> parts;
            for (auto stem = Zero<ASizeT>(); stem < stems.getCount(); ++stem)
            {
                parts.push_back({static_cast<Int>(stem), Zero<Float>(), One<Float>(), One<Int>()});
            }
            return stems.parts(parts, motions);
        }
    }

    Float earthHeld(const Float decay) noexcept
    {
        return mix(One<Float>(), LeastEarth, decay);
    }

    void addRootPlate(
        const TreeStems& trunks, const TreeDamage& damage, const FallMotions& motions, TreeSkeleton& tree
    )
    {
        const auto trunkRadius = trunks.getRingRadii()[Zero<ASizeT>()];
        const auto middle = trunks.getPoints().one(Zero<ASizeT>());
        const auto seed = shading::deriveSeed(damage.seed, RootsUse);
        TreeStems roots(Roots, RootSegments, RootSides);
        for (auto root = Zero<UInt_32>(); root < Roots; ++root)
        {
            const auto random = [own = shading::deriveSeed(seed, root)](const UInt_32 use)
            {
                return laneRandom(UInt8_32(own), use)[Zero<ASizeT>()];
            };
            const auto sinks = root % Sinkers == Sinkers - One<UInt_32>();
            const auto turn = Two<Float>() * Pi<Float>()
                * (static_cast<Float>(root) + static_cast<Float>(0.8) * random(TurnUse)) / static_cast<Float>(Roots);
            const auto reach = damage.rootRadius
                * mix(static_cast<Float>(0.75), static_cast<Float>(1.35), random(LengthUse))
                * (sinks ? static_cast<Float>(0.6) : One<Float>());
            const auto down = damage.rootDepth
                * (sinks ? static_cast<Float>(1.7) : mix(static_cast<Float>(0.3), One<Float>(), random(DepthUse)));
            const auto thickness = trunkRadius
                * mix(static_cast<Float>(0.12), static_cast<Float>(0.4), random(ThicknessUse));
            const auto bend = static_cast<Float>(1.1) * (Two<Float>() * random(BendUse) - One<Float>());
            // the points first, their directions from one to the next
            std::array<Float4, RootSegments + 1> points;
            for (auto ring = Zero<UInt_32>(); ring <= RootSegments; ++ring)
            {
                const auto share = static_cast<Float>(ring) / static_cast<Float>(RootSegments);
                const auto angle = turn + bend * sqr(share);
                const auto out = Half<Float>() * trunkRadius + reach * share;
                points[ring] = middle + Float4(
                    out * vectorization::cos(angle), -down * share * (Two<Float>() - share) - Half<Float>() * thickness,
                    out * vectorization::sin(angle), Zero<Float>()
                );
            }
            for (auto ring = Zero<UInt_32>(); ring <= RootSegments; ++ring)
            {
                const auto share = static_cast<Float>(ring) / static_cast<Float>(RootSegments);
                const auto direction = normalize3(
                    points[min(ring + One<UInt_32>(), RootSegments)] - points[ring == Zero<UInt_32>() ? ring
                                                                                  : ring - One<UInt_32>()]
                );
                const auto up = OneY<Float4>();
                roots.setRing(
                    root, ring, points[ring], direction,
                    normalize3(up - direction * Float4(dot3(up, direction))),
                    thickness * mix(One<Float>(), static_cast<Float>(0.12), share)
                );
            }
        }
        tree.roots = fallen(roots, motions);

        TreeStems earth(One<ASizeT>(), static_cast<UInt_32>(EarthRadii.size()) - One<UInt_32>(), EarthSides);
        const auto held = earthHeld(damage.decay);
        for (auto ring = Zero<UInt_32>(); ring < EarthRadii.size(); ++ring)
        {
            earth.setRing(
                Zero<ASizeT>(), ring,
                middle - OneY<Float4>() * Float4(damage.rootDepth * held * static_cast<Float>(EarthDepths[ring])),
                -OneY<Float4>(), OneX<Float4>(), damage.rootRadius * held * static_cast<Float>(EarthRadii[ring])
            );
        }
        // (closed towards the trunk: it was the ground)
        earth.setBase(Zero<ASizeT>(), StemBase::Broken);
        tree.earth = fallen(earth, motions);
    }
}
