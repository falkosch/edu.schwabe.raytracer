#include "scenemodel/true_anomaly.h"
#include "../stdafx.h"

#include <cmath>
#include <numbers>

namespace scenemodel
{
    double trueAnomaly(const double meanAnomaly, const double eccentricity) noexcept
    {
        constexpr auto Turn = 2.0 * std::numbers::pi;
        const auto within = meanAnomaly - Turn * std::round(meanAnomaly / Turn);
        const auto mean = std::abs(within);
        // E - e sin E = M by Newton's steps from the far end of the orbit, where they fall towards the root whatever
        // the eccentricity: a handful at the planets', some dozens near 1
        constexpr auto MaxSteps = 100;
        auto eccentric = std::numbers::pi;
        for (auto step = 0; step < MaxSteps; ++step)
        {
            const auto next = eccentric
                - (eccentric - eccentricity * std::sin(eccentric) - mean) / (1.0 - eccentricity * std::cos(eccentric));
            if (!(next < eccentric))
            {
                break;
            }
            eccentric = next;
        }
        const auto anomaly = 2.0 * std::atan2(
            std::sqrt(1.0 + eccentricity) * std::sin(eccentric / 2.0),
            std::sqrt(1.0 - eccentricity) * std::cos(eccentric / 2.0)
        );
        return std::copysign(anomaly, within);
    }
}
