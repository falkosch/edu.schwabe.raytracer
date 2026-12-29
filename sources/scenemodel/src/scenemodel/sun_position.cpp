#include "scenemodel/sun_position.h"
#include "../stdafx.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace scenemodel
{
    namespace
    {
        // The Earth's orbit as in 2000 (the Astronomical Almanac's low-precision elements): the mean sun's longitude
        // at January 1, 0 h (degrees from the vernal equinox), the sun's longitude at perihelion, the eccentricity, and
        // the mean motion over the tropical year, the calendar's (degrees per day)
        constexpr auto MeanLongitudeAtNewYear = 279.96718;
        constexpr auto PerihelionLongitude = 282.932;
        constexpr auto Eccentricity = 0.016709;
        constexpr auto MeanMotion = 360.0 / 365.2422;

        constexpr auto PerDegree = std::numbers::pi / 180.0;

        // An angle in degrees within [-180, 180)
        [[nodiscard]] double aroundZero(const double degrees) noexcept
        {
            return degrees - 360.0 * std::floor((degrees + 180.0) / 360.0);
        }

        // The mean sun's longitude (degrees) on the day of the year at the time (hours)
        [[nodiscard]] double meanLongitudeAt(const Float day, const Float time) noexcept
        {
            const auto days = static_cast<double>(day) - 1.0 + static_cast<double>(time) / 24.0;
            return MeanLongitudeAtNewYear + MeanMotion * days;
        }

        // The mean sun's right ascension (degrees): it runs backwards where the planet turns against its orbit (its
        // axial tilt in radians)
        [[nodiscard]] double meanRightAscensionOf(const double meanLongitude, const double tilt) noexcept
        {
            return std::cos(tilt) >= 0.0 ? meanLongitude : -meanLongitude;
        }

        // The true anomaly (radians) of a mean anomaly (radians): Kepler's equation E - e sin E = M by Newton's steps
        // (four reach double precision at the Earth's eccentricity)
        [[nodiscard]] double trueAnomaly(const double meanAnomaly) noexcept
        {
            auto eccentric = meanAnomaly + Eccentricity * std::sin(meanAnomaly);
            for (auto step = 0; step < 4; ++step)
            {
                eccentric -= (eccentric - Eccentricity * std::sin(eccentric) - meanAnomaly)
                             / (1.0 - Eccentricity * std::cos(eccentric));
            }
            return 2.0
                   * std::atan2(
                       std::sqrt(1.0 + Eccentricity) * std::sin(eccentric / 2.0),
                       std::sqrt(1.0 - Eccentricity) * std::cos(eccentric / 2.0)
                   );
        }
    }

    SunPosition sunPosition(const Float latitude, const Float day, const Float time, const Float axialTilt) noexcept
    {
        // one position per sky, scalar, in double as the Almanac's formulas
        const auto hours = static_cast<double>(time);

        // the orbit: the mean sun's longitude by the days, the true sun's by its anomaly
        const auto meanLongitude = meanLongitudeAt(day, time);
        const auto longitude =
            trueAnomaly((meanLongitude - PerihelionLongitude) * PerDegree) + PerihelionLongitude * PerDegree;

        // the tilt: the sun's declination and right ascension over the planet's equator
        const auto tilt = static_cast<double>(axialTilt) * PerDegree;
        const auto declination = std::asin(std::sin(tilt) * std::sin(longitude));
        const auto rightAscension = std::atan2(std::cos(tilt) * std::sin(longitude), std::cos(longitude));

        // the turn: the mean sun's hour angle by the time, the true sun's by the equation of time, the mean sun's right
        // ascension less the true sun's
        const auto meanRightAscension = meanRightAscensionOf(meanLongitude, tilt);
        const auto hourAngle =
            (15.0 * (hours - 12.0) + aroundZero(meanRightAscension - rightAscension / PerDegree)) * PerDegree;

        // the place: up, north and east of the sun's direction
        const auto phi = static_cast<double>(latitude) * PerDegree;
        const auto up =
            std::sin(phi) * std::sin(declination) + std::cos(phi) * std::cos(declination) * std::cos(hourAngle);
        const auto north =
            std::sin(declination) * std::cos(phi) - std::cos(declination) * std::cos(hourAngle) * std::sin(phi);
        const auto east = -std::cos(declination) * std::sin(hourAngle);
        const auto elevation = std::asin(std::clamp(up, -1.0, 1.0)) / PerDegree;
        const auto azimuth = std::atan2(east, north) / PerDegree;
        return {static_cast<Float>(elevation), static_cast<Float>(azimuth < 0.0 ? azimuth + 360.0 : azimuth)};
    }

    Float siderealTime(const Float day, const Float time, const Float axialTilt) noexcept
    {
        // the mean sun's right ascension and its hour angle
        const auto degrees =
            meanRightAscensionOf(meanLongitudeAt(day, time), static_cast<double>(axialTilt) * PerDegree)
            + 15.0 * (static_cast<double>(time) - 12.0);
        return static_cast<Float>(degrees - 360.0 * std::floor(degrees / 360.0));
    }
}
