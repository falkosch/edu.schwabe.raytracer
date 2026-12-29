#include "scenemodel/star_orientation.h"
#include "../stdafx.h"

#include "scenemodel/celestial_places.h"

#include <cmath>
#include <numbers>

namespace scenemodel
{
    MFloat4x4 starOrientation(const BackgroundModel& background, const StarsModel& stars) noexcept
    {
        // the sine and the cosine of an angle in degrees
        const auto turnOf = [](const Float degrees)
        {
            const auto radians = static_cast<double>(degrees) * std::numbers::pi / 180.0;
            return std::pair{
                Float4(static_cast<Float>(std::sin(radians))), Float4(static_cast<Float>(std::cos(radians)))
            };
        };

        const auto equator = transpose(equatorialFrame(background));
        const auto& equinox = equator.row0;
        const auto& solstice = equator.row1;
        const auto& pole = equator.row2;

        // the galaxy's plane: from where it crosses the equator northwards, 90 degrees along it, and its middle
        const auto [nodeSine, nodeCosine] = turnOf(stars.galaxyNode);
        const auto [tiltSine, tiltCosine] = turnOf(stars.galaxyTilt);
        const auto [centerSine, centerCosine] = turnOf(stars.galaxyCenter);
        const auto node = equinox * nodeCosine + solstice * nodeSine;
        const auto beyondNode = (solstice * nodeCosine - equinox * nodeSine) * tiltCosine + pole * tiltSine;
        const auto center = node * centerCosine + beyondNode * centerSine;
        const auto beyondCenter = beyondNode * centerCosine - node * centerSine;
        const auto galacticPole = zeroW(cross3(center, beyondCenter));
        return transpose(MFloat4x4(center, galacticPole, -beyondCenter, OneW<Float4>()));
    }
}
