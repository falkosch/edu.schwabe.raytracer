#include "raytracing/shading/caustics/CausticMap.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer
{
    namespace
    {
        // The diffuse rays' share of the photons, and how many of these a disc holds: a hit's light is noisy, but
        // hundreds of rays that see the photons all over a surface add up to their light
        constexpr ASizeT CoarseStep = 8;
        constexpr auto CoarseNeighbours = static_cast<Float>(10);

        // How many times its neighbours a disc takes where the photons lie evenly: half the noise under a ball lens for
        // a tenth more CPU time, and no more for 6 or 8 times as many
        constexpr auto MostGrowth = static_cast<Float>(4);

        // How many neighbours a photon's disc holds of a number of photons: with n of them in the disc the light's
        // noise goes as n^(-1/2) and its blur as the disc's area, n per all photons, so that both shrink together where
        // n grows as their number to the power 2/3. Only up to a number, from 46000 photons on: more of them then make
        // the caustics sharper alone, by the root of their number (four times as many, half the blur), as the noise is
        // little by then and even light takes more neighbours (MostGrowth). Without the bound the blur shrank by the
        // sixth root: 32 times the photons, barely another image for twice the time (the net of light under rippled
        // water, still a blur with 4 million photons)
        [[nodiscard]] Float neighboursOf(const ASizeT photons) noexcept
        {
            constexpr auto Share = static_cast<Float>(0.1);
            constexpr auto Least = static_cast<Float>(24);
            constexpr auto Most = static_cast<Float>(128);
            const auto root = std::cbrt(static_cast<Float>(photons));
            return clamp(Share * root * root, Least, Most);
        }
    }

    CausticMap::CausticMap(
        const CausticPhotonTree::Photons& photons, const Float4& eye, const Float pixelAngle,
        const CausticPhotonTree::Probe& probe, const Float wavelengthStep,
        const CausticPhotonTree::Cancelled& cancelled
    )
        : photonCount(photons.size()),
          fine(
              photons, One<ASizeT>(), neighboursOf(photons.size()), MostGrowth, eye, pixelAngle, probe,
              wavelengthStep, cancelled
          ),
          coarse(photons, CoarseStep, CoarseNeighbours, One<Float>(), eye, pixelAngle, probe, wavelengthStep, cancelled)
    {
    }

    CausticLight CausticMap::lightAt(
        const SpectralContext& context, const Float4& point, const Float4& normal, const bool coarseOnly
    ) const noexcept
    {
        return (coarseOnly ? coarse : fine).lightAt(context, point, normal);
    }

    ASizeT CausticMap::size() const noexcept
    {
        return photonCount;
    }
}
