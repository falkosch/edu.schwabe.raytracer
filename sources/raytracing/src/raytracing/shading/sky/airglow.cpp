#include "raytracing/shading/sky/airglow.h"
#include "../../../stdafx.h"

#include "raytracing/shading/sky/air_transmittance.h"
#include "raytracing/shading/sky/sunlight.h"

#include <array>
#include <cmath>

namespace raytracer::sky
{
    namespace
    {
        // At the zenith, seen from the ground, per the Sun's light outside the air (1 / sr)
        [[nodiscard]] Float8 zenithPerSunlight(const Float8& wavelengths) noexcept
        {
            // the middles of U, B, V, R, I and J, and by how many magnitudes the square arcsecond is darker there than
            // the Sun: 22 in V and the night's colours (Patat 2003; J: Cuby et al. 2000), less the Sun's magnitudes
            // (Willmer 2018, in Johnson's U, B and V, Cousins' R and I and 2MASS's J: -25.97, -26.13, -26.76, -27.14,
            // -27.47, -27.90)
            constexpr std::array Middles{365.0, 445.0, 551.0, 658.0, 806.0, 1250.0};
            constexpr std::array Darker{48.64, 49.16, 48.76, 48.40, 47.57, 44.4};
            auto magnitudes = Float8(static_cast<Float>(Darker.front()));
            for (auto index = One<ASizeT>(); index < Middles.size(); ++index)
            {
                const auto from = Middles[index - One<ASizeT>()];
                const auto way = clamp(
                    (wavelengths - Float8(static_cast<Float>(from)))
                        * Float8(static_cast<Float>(1.0 / (Middles[index] - from))), Zero<Float8>(), One<Float8>()
                );
                magnitudes += way * Float8(static_cast<Float>(Darker[index] - Darker[index - One<ASizeT>()]));
            }
            // 10^(-0.4 m) per square arcsecond, of which a steradian has 4.25e10
            constexpr auto NaturalPerMagnitude = static_cast<Float>(-0.4 * 2.302585092994046);
            constexpr auto LogarithmOfSteradian = static_cast<Float>(24.47383);
            return exp(magnitudes * Float8(NaturalPerMagnitude) + Float8(LogarithmOfSteradian));
        }
    }

    Float8 airglowLayer(const Float turbidity, const Float8& wavelengths) noexcept
    {
        return zenithPerSunlight(wavelengths) * sunlight(wavelengths)
            / airTransmittance(One<Float>(), turbidity, wavelengths);
    }

    Float airglowLength(const Float height) noexcept
    {
        // van Rhijn's 1 / sqrt(1 - (R / (R + h))^2 sin^2 z)
        constexpr auto Ratio = 6378.0 / (6378.0 + 87.0);
        constexpr auto Squared = static_cast<Float>(Ratio * Ratio);
        const auto sine = clamp(height, Zero<Float>(), One<Float>());
        return One<Float>() / vectorization::sqrt(One<Float>() - Squared * (One<Float>() - sine * sine));
    }

    Float8 airglow(const Float height, const Float turbidity, const Float8& wavelengths) noexcept
    {
        return airglowLayer(turbidity, wavelengths) * airTransmittance(height, turbidity, wavelengths)
            * Float8(airglowLength(height));
    }

    Float airglowLuminance(const Float height, const Float turbidity) noexcept
    {
        // (the air's transmittance where the eye sees best)
        static const auto Zenith = luminanceOf(tabulatedLight(
            [](const Float8& wavelengths) { return zenithPerSunlight(wavelengths) * sunlight(wavelengths); }
        ));
        const auto green = Float8(static_cast<Float>(555));
        const auto passed = x1(airTransmittance(height, turbidity, green))
            / x1(airTransmittance(One<Float>(), turbidity, green));
        return Zenith * passed * airglowLength(height);
    }
}
