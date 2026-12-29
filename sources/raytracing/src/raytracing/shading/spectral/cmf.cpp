#include "raytracing/shading/spectral/cmf.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/spectral/table_lookup.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

#include <algorithm>
#include <array>

namespace raytracer::spectral
{
    static constexpr ASizeT TABLE_SIZE = 81;
    static constexpr auto TABLE_STEP = static_cast<Float>(5);

    // CIE 1931 2-degree observer, 380-780nm at 5nm step (81 entries)
    // Source: CIE 015:2004 Table 1

    static constexpr std::array<Float, TABLE_SIZE> g_xBar = floatArray({
        0.001368, 0.002236, 0.004243, 0.007650, 0.014310, // 380-400
        0.023190, 0.043510, 0.077630, 0.134380, 0.214770, // 405-425
        0.283900, 0.328500, 0.348280, 0.348060, 0.336200, // 430-450
        0.318700, 0.290800, 0.251100, 0.195360, 0.142100, // 455-475
        0.095640, 0.058000, 0.032010, 0.014700, 0.004900, // 480-500
        0.002400, 0.009300, 0.029100, 0.063270, 0.109600, // 505-525
        0.165500, 0.225750, 0.290400, 0.359700, 0.433450, // 530-550
        0.512050, 0.594500, 0.678400, 0.762100, 0.842500, // 555-575
        0.916300, 0.978600, 1.026300, 1.056700, 1.062200, // 580-600
        1.045600, 1.002600, 0.938400, 0.854450, 0.751400, // 605-625
        0.642400, 0.541900, 0.447900, 0.360800, 0.283500, // 630-650
        0.218700, 0.164900, 0.121200, 0.087400, 0.063600, // 655-675
        0.046770, 0.032900, 0.022700, 0.015840, 0.011359, // 680-700
        0.008111, 0.005790, 0.004109, 0.002899, 0.002049, // 705-725
        0.001440, 0.001000, 0.000690, 0.000476, 0.000332, // 730-750
        0.000235, 0.000166, 0.000117, 0.000083, 0.000059, // 755-775
        0.000042 // 780
    });

    static constexpr std::array<Float, TABLE_SIZE> g_yBar = floatArray({
        0.000039, 0.000064, 0.000120, 0.000217, 0.000396, // 380-400
        0.000640, 0.001210, 0.002180, 0.004000, 0.007300, // 405-425
        0.011600, 0.016840, 0.023000, 0.029800, 0.038000, // 430-450
        0.048000, 0.060000, 0.073900, 0.090980, 0.112600, // 455-475
        0.139020, 0.169300, 0.208020, 0.258600, 0.323000, // 480-500
        0.407300, 0.503000, 0.608200, 0.710000, 0.793200, // 505-525
        0.862000, 0.914850, 0.954000, 0.980300, 0.994950, // 530-550
        1.000000, 0.995000, 0.978600, 0.952000, 0.915400, // 555-575
        0.870000, 0.816300, 0.757000, 0.694900, 0.631000, // 580-600
        0.566800, 0.503000, 0.441200, 0.381000, 0.321000, // 605-625
        0.265000, 0.217000, 0.175000, 0.138200, 0.107000, // 630-650
        0.081600, 0.061000, 0.044580, 0.032000, 0.023200, // 655-675
        0.017000, 0.011920, 0.008210, 0.005723, 0.004102, // 680-700
        0.002929, 0.002091, 0.001484, 0.001047, 0.000740, // 705-725
        0.000520, 0.000361, 0.000249, 0.000172, 0.000120, // 730-750
        0.000085, 0.000060, 0.000042, 0.000030, 0.000021, // 755-775
        0.000015 // 780
    });

    static constexpr std::array<Float, TABLE_SIZE> g_zBar = floatArray({
        0.006450, 0.010550, 0.020050, 0.036210, 0.067850, // 380-400
        0.110200, 0.207400, 0.371300, 0.645600, 1.039050, // 405-425
        1.385600, 1.622960, 1.747060, 1.782600, 1.772110, // 430-450
        1.744100, 1.669200, 1.528100, 1.287640, 1.041900, // 455-475
        0.812950, 0.616200, 0.465180, 0.353300, 0.272000, // 480-500
        0.212300, 0.158200, 0.111700, 0.078250, 0.057250, // 505-525
        0.042160, 0.029840, 0.020300, 0.013400, 0.008750, // 530-550
        0.005750, 0.003900, 0.002750, 0.002100, 0.001800, // 555-575
        0.001650, 0.001400, 0.001100, 0.001000, 0.000800, // 580-600
        0.000600, 0.000340, 0.000240, 0.000190, 0.000100, // 605-625
        0.000050, 0.000030, 0.000020, 0.000010, 0.000000, // 630-650
        0.000000, 0.000000, 0.000000, 0.000000, 0.000000, // 655-675
        0.000000, 0.000000, 0.000000, 0.000000, 0.000000, // 680-700
        0.000000, 0.000000, 0.000000, 0.000000, 0.000000, // 705-725
        0.000000, 0.000000, 0.000000, 0.000000, 0.000000, // 730-750
        0.000000, 0.000000, 0.000000, 0.000000, 0.000000, // 755-775
        0.000000 // 780
    });

    // Beyond the visible range, where the CIE's table goes on: 360 to 380 and 780 to 830 nm (CIE 018:2019, DOI
    // 10.25039/CIE.DS.xvudnb9b)
    static constexpr auto ULTRAVIOLET_MIN = static_cast<Float>(360);
    static constexpr auto g_xBarUltraviolet = floatArray({0.0001299, 0.0002321, 0.0004149, 0.0007416, 0.001368});
    static constexpr auto g_yBarUltraviolet = floatArray({0.000003917, 0.000006965, 0.00001239, 0.00002202, 0.000039});
    static constexpr auto g_zBarUltraviolet = floatArray({0.0006061, 0.001086, 0.001946, 0.003486, 0.006450});
    static constexpr auto INFRARED_MAX = static_cast<Float>(830);
    static constexpr auto g_xBarInfrared = floatArray({
        0.00004150994, 0.00002935326, 0.00002067383, 0.00001455977, 0.00001025398, 0.000007221456, 0.000005085868,
        0.000003581652, 0.000002522525, 0.000001776509, 0.000001251141
    });
    static constexpr auto g_yBarInfrared = floatArray({
        0.00001499, 0.0000106, 0.0000074657, 0.0000052578, 0.0000037029, 0.0000026078, 0.0000018366, 0.0000012934,
        0.00000091093, 0.00000064153, 0.00000045181
    });

    // the functions' peaks: linear between the table's steps, so the largest entries
    static constexpr auto PEAK_X_BAR = std::ranges::max(g_xBar);
    static constexpr auto PEAK_Y_BAR = std::ranges::max(g_yBar);
    static constexpr auto PEAK_Z_BAR = std::ranges::max(g_zBar);

    // The functions where some of the wavelengths lie beyond the visible range, 0 beyond the CIE's table
    static CmfSample cmfBeyond(const Float8& wavelengths, const CmfSample& visible) noexcept
    {
        const auto isBelow = wavelengths < Float8(LAMBDA_MIN);
        const auto isAbove = wavelengths > Float8(LAMBDA_MAX);
        const auto isOutside = (wavelengths < Float8(ULTRAVIOLET_MIN)) | (wavelengths > Float8(INFRARED_MAX));
        const auto below = tableCoordinates(wavelengths, ULTRAVIOLET_MIN, TABLE_STEP, g_xBarUltraviolet.size());
        const auto above = tableCoordinates(wavelengths, LAMBDA_MAX, TABLE_STEP, g_xBarInfrared.size());
        const auto of = [&](const Float8& inside, const Float8& ultraviolet, const Float8& infrared)
        {
            return select(isOutside, Zero<Float8>(), select(isBelow, ultraviolet, select(isAbove, infrared, inside)));
        };
        return CmfSample{
            of(visible.xBar, lookupTable(g_xBarUltraviolet.data(), below), lookupTable(g_xBarInfrared.data(), above)),
            of(visible.yBar, lookupTable(g_yBarUltraviolet.data(), below), lookupTable(g_yBarInfrared.data(), above)),
            of(visible.zBar, lookupTable(g_zBarUltraviolet.data(), below), Zero<Float8>())
        };
    }

    CmfSample cmfAt(const Float8& wavelengths) noexcept
    {
        const auto coordinates = tableCoordinates(wavelengths, LAMBDA_MIN, TABLE_STEP, TABLE_SIZE);
        const auto visible = CmfSample{
            lookupTable(g_xBar.data(), coordinates),
            lookupTable(g_yBar.data(), coordinates),
            lookupTable(g_zBar.data(), coordinates)
        };
        // a branch: the observer's wavelengths are all visible
        if (anyTrue((wavelengths < Float8(LAMBDA_MIN)) | (wavelengths > Float8(LAMBDA_MAX))))
        {
            return cmfBeyond(wavelengths, visible);
        }
        return visible;
    }

    Float8 visibilityAt(const CmfSample& cmf) noexcept
    {
        return max(max(cmf.xBar / Float8(PEAK_X_BAR), cmf.yBar / Float8(PEAK_Y_BAR)), cmf.zBar / Float8(PEAK_Z_BAR));
    }
}
