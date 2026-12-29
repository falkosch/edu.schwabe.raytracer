#include "scenemodel/star_orientation.h"
#include "../stdafx.h"

#include "scenemodel/sun_position.h"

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

        // the place: up, north and east in the scene
        const auto up = OneY<Float4>();
        const auto [northSine, northCosine] = turnOf(background.north);
        const auto north = OneX<Float4>() * northSine - OneZ<Float4>() * northCosine;
        const auto east = OneX<Float4>() * northCosine + OneZ<Float4>() * northSine;

        // the sky: the celestial pole and two directions on the equator, at the right ascensions 0 and 90 degrees,
        // whose hour angles are the sidereal time and 90 degrees less
        const auto [latitudeSine, latitudeCosine] = turnOf(background.latitude);
        const auto [timeSine, timeCosine] = turnOf(siderealTime(background.day, background.time, background.axialTilt));
        const auto pole = up * latitudeSine + north * latitudeCosine;
        const auto meridian = up * latitudeCosine - north * latitudeSine;
        const auto equinox = meridian * timeCosine - east * timeSine;
        const auto solstice = meridian * timeSine + east * timeCosine;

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
