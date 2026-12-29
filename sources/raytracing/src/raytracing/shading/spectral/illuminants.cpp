#include "raytracing/shading/spectral/illuminants.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/spectral/blackbody.h"
#include "raytracing/shading/spectral/table_lookup.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

#include <array>

namespace raytracer::spectral
{
    static constexpr ASizeT TABLE_SIZE = 81;
    static constexpr auto TABLE_STEP = static_cast<Float>(5);

    static constexpr std::array<Float, TABLE_SIZE> g_D65 = floatArray({
        49.9755, 52.3118, 54.6482, 68.7015, 82.7549,
        87.1204, 91.4860, 92.4589, 93.4318, 90.0570,
        86.6823, 95.7736, 104.8650, 110.9360, 117.0080,
        117.4100, 117.8120, 116.3360, 114.8610, 115.3920,
        115.9230, 112.3670, 108.8110, 109.0820, 109.3540,
        108.5780, 107.8020, 106.2960, 104.7900, 106.2390,
        107.6890, 106.0470, 104.4050, 104.2250, 104.0460,
        102.0230, 100.0000, 98.1671, 96.3342, 96.0611,
        95.7880, 92.2368, 88.6856, 89.3459, 90.0062,
        89.8026, 89.5991, 88.6489, 87.6987, 85.4936,
        83.2886, 83.4939, 83.6992, 81.8630, 80.0268,
        80.1207, 80.2146, 81.2462, 82.2778, 80.2810,
        78.2842, 74.0027, 69.7213, 70.6652, 71.6091,
        72.9790, 74.3490, 67.9765, 61.6040, 65.7448,
        69.8856, 72.4863, 75.0870, 69.3398, 63.5927,
        55.0054, 46.4182, 56.6118, 66.8054, 65.0941,
        63.3828
    });

    // D65 beyond the visible range (the CIE's table, DOI 10.25039/CIE.DS.hjfjmt59): 300 to 380 and 780 to 830 nm
    static constexpr auto ULTRAVIOLET_MIN = static_cast<Float>(300);
    static constexpr auto g_D65Ultraviolet = floatArray({
        0.0341, 1.6643, 3.2945, 11.7652, 20.236, 28.6447, 37.0535, 38.5011, 39.9488, // 300-340
        42.4302, 44.9117, 45.775, 46.6383, 49.3637, 52.0891, 51.0323, 49.9755 // 345-380
    });
    static constexpr auto INFRARED_MAX = static_cast<Float>(830);
    static constexpr auto g_D65Infrared = floatArray({
        63.3828, 63.8434, 64.304, 61.8779, 59.4519, 55.7054, 51.959, 54.6998, 57.4406, 58.8765, 60.3125 // 780-830
    });

    // The temperature whose daylight D65 is (K)
    static constexpr auto D65_TEMP = static_cast<Float>(6504);

    static constexpr auto ILLUMINANT_A_TEMP = static_cast<Float>(2856);
    static constexpr auto NORMALIZATION_WAVELENGTH = static_cast<Float>(560);
    static constexpr auto NORMALIZATION_VALUE = static_cast<Float>(100);

    // CIE illuminant A is a Planckian radiator at 2856 K, normalized to 100 at 560nm.
    static Float8 illuminantA(const Float8& wavelengths) noexcept
    {
        const auto atNormalizationWavelength = x1(blackbody(ILLUMINANT_A_TEMP, Float8(NORMALIZATION_WAVELENGTH)));
        return blackbody(ILLUMINANT_A_TEMP, wavelengths) * (NORMALIZATION_VALUE / atNormalizationWavelength);
    }

    // D65 where some of the wavelengths aren't visible: its table, 0 below 300 nm, and beyond 830 nm, where the CIE's
    // table ends, a Planckian radiator of its temperature that joins on
    static Float8 d65Beyond(const Float8& wavelengths, const Float8& visible) noexcept
    {
        const auto ultraviolet = lookupTable(
            g_D65Ultraviolet.data(), tableCoordinates(wavelengths, ULTRAVIOLET_MIN, TABLE_STEP, g_D65Ultraviolet.size())
        );
        const auto infrared = lookupTable(
            g_D65Infrared.data(), tableCoordinates(wavelengths, LAMBDA_MAX, TABLE_STEP, g_D65Infrared.size())
        );
        const auto planckian = blackbody(D65_TEMP, max(wavelengths, Float8(INFRARED_MAX)))
            * Float8(g_D65Infrared.back() / x1(blackbody(D65_TEMP, Float8(INFRARED_MAX))));
        const auto below = select(wavelengths < Float8(ULTRAVIOLET_MIN), Zero<Float8>(), ultraviolet);
        const auto above = select(wavelengths > Float8(INFRARED_MAX), planckian, infrared);
        return select(
            wavelengths < Float8(LAMBDA_MIN), below, select(wavelengths > Float8(LAMBDA_MAX), above, visible)
        );
    }

    static Float8 illuminantD65(const Float8& wavelengths) noexcept
    {
        const auto visible =
            lookupTable(g_D65.data(), tableCoordinates(wavelengths, LAMBDA_MIN, TABLE_STEP, TABLE_SIZE));
        // a branch: the observer's wavelengths are all visible
        if (anyTrue((wavelengths < Float8(LAMBDA_MIN)) | (wavelengths > Float8(LAMBDA_MAX))))
        {
            return d65Beyond(wavelengths, visible);
        }
        return visible;
    }

    Float8 illuminantAt(const Illuminant illuminant, const Float8& wavelengths) noexcept
    {
        switch (illuminant)
        {
        case Illuminant::D65:
            return illuminantD65(wavelengths);
        case Illuminant::A:
            return illuminantA(wavelengths);
        }
        return Zero<Float8>();
    }
}
