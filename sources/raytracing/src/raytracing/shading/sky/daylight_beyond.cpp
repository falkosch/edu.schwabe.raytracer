#include "raytracing/shading/sky/daylight_beyond.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/spectral/table_lookup.h"

#include <vectorization.h>

namespace raytracer::sky
{
    namespace
    {
        // The spectra of ASTM G173-03 (from SMARTS 2.9.2, Gueymard 2004): means over 10 nm per that of 700 to 740 nm,
        // the last band's, and over 5 nm per that of 310 to 330 nm, the first's. The direct light, and the global light
        // on a surface tilted by 37 degrees less the direct one's part (the cosine 0.981)
        constexpr auto InfraredFirst = static_cast<Float>(720);
        constexpr auto InfraredStep = static_cast<Float>(10);
        constexpr auto SunInfrared = floatArray({
            1.0000, 0.9390, 1.0259, 1.0425, 0.6651, 0.9162, 0.9885, 0.9471, 0.9203, 0.8808, // 720-810
            0.7488, 0.7956, 0.8550, 0.8217, 0.8421, 0.8060, 0.8045, 0.7764, 0.6083, 0.5832, // 820-910
            0.6065, 0.4025, 0.2650, 0.2920, 0.3604, 0.5298, 0.5655, 0.6433, 0.6372, 0.6232, // 920-1010
            0.6077, 0.5981, 0.5852, 0.5692, 0.5515, 0.5332, 0.5203, 0.4914, 0.4367, 0.3402 // 1020-1110
        });
        constexpr auto SkyInfrared = floatArray({
            1.0000, 0.9165, 1.0038, 1.0046, 0.6099, 0.8397, 0.9027, 0.8475, 0.8091, 0.7589, // 720-810
            0.6215, 0.6590, 0.7096, 0.6750, 0.6835, 0.6471, 0.6377, 0.6063, 0.4536, 0.4288, // 820-910
            0.4458, 0.2846, 0.1774, 0.1950, 0.2415, 0.3677, 0.3919, 0.4510, 0.4437, 0.4296, // 920-1010
            0.4147, 0.4042, 0.3914, 0.3770, 0.3616, 0.3459, 0.3339, 0.3107, 0.2696, 0.2031 // 1020-1110
        });
        constexpr auto UltravioletFirst = static_cast<Float>(300);
        constexpr auto UltravioletStep = static_cast<Float>(5);
        constexpr auto SunUltraviolet = floatArray({
            0.0054, 0.0708, 0.2703, 0.5772, 1.0000 // 300-320
        });
        constexpr auto SkyUltraviolet = floatArray({
            0.0072, 0.0720, 0.2706, 0.5866, 1.0000 // 300-320
        });

        // (both tables begin and end with 1 where the bands do)
        [[nodiscard]] Float8 beyond(
            const decltype(SunUltraviolet)& ultraviolet, const decltype(SunInfrared)& infrared,
            const Float8& wavelengths
        ) noexcept
        {
            return spectral::lookupTable(
                       ultraviolet.data(), spectral::tableCoordinates(
                                               wavelengths, UltravioletFirst, UltravioletStep, ultraviolet.size()
                                           )
                   )
                * spectral::lookupTable(
                       infrared.data(),
                       spectral::tableCoordinates(wavelengths, InfraredFirst, InfraredStep, infrared.size())
                );
        }
    }

    Float8 sunBeyond(const Float8& wavelengths) noexcept
    {
        return beyond(SunUltraviolet, SunInfrared, wavelengths);
    }

    Float8 skyBeyond(const Float8& wavelengths) noexcept
    {
        return beyond(SkyUltraviolet, SkyInfrared, wavelengths);
    }
}
