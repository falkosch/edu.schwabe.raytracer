#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // What falls from the clouds of a layer, down to where the air has taken it up again or to the ground: rain, snow
    // from clouds in the frost, or the ice crystals whose trails are the hooks of cirrus. It leaves the clouds with
    // their wind and falls into slower air, so it hangs behind them on a curve
    class Precipitation
    {
    public:
        enum class Kind
        {
            Rain,
            Snow,
            Crystals
        };

        // Nothing
        Precipitation() noexcept = default;

        // rate: how much falls at the base, in mm of water per hour; base: how high (m)
        // that is; windSpeed: the wind's there (m/s), which grows with the height from the ground up
        Precipitation(Kind kind, Float rate, Float base, Float windSpeed) noexcept;

        // How far (m) below the base it goes, 0 for nothing; to the ground at most
        [[nodiscard]] Float reach() const noexcept;

        // How much light it takes per metre right under the base
        [[nodiscard]] Float most() const noexcept;

        // The share of that at depths (m) below the base
        [[nodiscard]] Float8 left(const Float8& depths) const noexcept;

        // How far (m) the clouds have gone ahead of it at depths below the base
        [[nodiscard]] Float8 behind(const Float8& depths) const noexcept;

    private:
        Float length{};
        Float extinction{};
        Float perLength{};
        Float bend{};
    };
}
