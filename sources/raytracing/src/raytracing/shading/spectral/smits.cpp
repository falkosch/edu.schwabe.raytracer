#include "raytracing/shading/spectral/smits.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/illuminants.h"
#include "raytracing/shading/spectral/table_lookup.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

#include <array>

namespace raytracer::spectral
{
    static constexpr ASizeT SMITS_SAMPLES = 32;
    static constexpr auto SMITS_LAMBDA_MIN = static_cast<Float>(380);
    static constexpr auto SMITS_LAMBDA_MAX = static_cast<Float>(720);

    // PBRT v3 wavelength grid for Smits basis spectra (32 samples, 380-720nm)
    // Karl vom Berge's re-derivation at higher resolution than Smits' original 10 bins.
    // Source: github.com/mmp/pbrt-v3, src/core/spectrum.cpp
    // Reference only: smitsBasisAt() derives the same grid from SMITS_LAMBDA_MIN/MAX.
    [[maybe_unused]] static constexpr std::array<Float, SMITS_SAMPLES> g_lambda = floatArray({
        380.000000, 390.967743, 401.935486, 412.903229, 423.870972, 434.838715,
        445.806458, 456.774200, 467.741943, 478.709686, 489.677429, 500.645172,
        511.612915, 522.580627, 533.548340, 544.516052, 555.483765, 566.451477,
        577.419189, 588.386902, 599.354614, 610.322327, 621.290039, 632.257751,
        643.225464, 654.193176, 665.160889, 676.128601, 687.096313, 698.064026,
        709.031738, 720.000000
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_white = floatArray({
        1.0618958571, 1.0615019980, 1.0614335380, 1.0622711655,
        1.0622036218, 1.0625059965, 1.0623938487, 1.0624706448,
        1.0625048145, 1.0624366131, 1.0620694239, 1.0613167587,
        1.0610334029, 1.0613868565, 1.0614215366, 1.0620336151,
        1.0625497455, 1.0624317488, 1.0625249141, 1.0624277664,
        1.0624749854, 1.0625538581, 1.0625326910, 1.0623922312,
        1.0623650980, 1.0625256477, 1.0612277620, 1.0594262609,
        1.0599810758, 1.0602547314, 1.0601263046, 1.0606565757
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_cyan = floatArray({
        1.0414628021, 1.0328661534, 1.0126146229, 1.0350460525,
        1.0078661447, 1.0422280385, 1.0442596738, 1.0535238290,
        1.0180776227, 1.0442729909, 1.0529362542, 1.0537034271,
        1.0533901869, 1.0537782701, 1.0527093770, 1.0530449040,
        1.0550554640, 1.0553673611, 1.0454306635, 0.6234895064,
        0.1803807161, -0.0076303759, -0.0001521785, -0.0075102257,
        -0.0021708639, 0.0006591947, 0.0122788153, -0.0044669776,
        0.0171197991, 0.0049211090, 0.0058762925, 0.0252593994
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_magenta = floatArray({
        0.9942213815, 0.9898693712, 0.9829365829, 0.9962786840,
        1.0198955019, 1.0166395501, 1.0220913179, 0.9965166604,
        1.0097766179, 1.0215422471, 0.6403195339, 0.0025012379,
        0.0065339940, 0.0028334080, -0.0000000001, -0.0090592292,
        0.0033936718, -0.0030638741, 0.2220393617, 0.6314114002,
        0.9748098558, 0.9720956233, 1.0173770303, 0.9987519432,
        0.9470172574, 0.8525862315, 0.9489779858, 0.9475187610,
        0.9959894419, 0.8630135150, 0.8915098785, 0.8486649265
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_yellow = floatArray({
        0.0055740623, -0.0047982832, -0.0052536564, -0.0064571480,
        -0.0059693515, -0.0021836716, 0.0167811206, 0.0960963554,
        0.2121735708, 0.3616913329, 0.5396101154, 0.7440881049,
        0.9220957115, 1.0460304298, 1.0513824989, 1.0511991822,
        1.0510530912, 1.0517397230, 1.0516043087, 1.0511944032,
        1.0511590326, 1.0516612465, 1.0514038527, 1.0515941029,
        1.0511460437, 1.0515123759, 1.0508871370, 1.0508923708,
        1.0477492816, 1.0493272144, 1.0435963333, 1.0392280772
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_red = floatArray({
        0.1657560487, 0.1184644280, 0.1240829333, 0.1137127206,
        0.0789924345, 0.0322056036, -0.0107983654, 0.0180519755,
        0.0053407197, 0.0136549187, -0.0059564214, -0.0018444365,
        -0.0105718844, -0.0029375521, -0.0107904763, -0.0080224307,
        -0.0022669168, 0.0070200240, -0.0081528469, 0.6077286697,
        0.9883156087, 0.9939169104, 1.0039338995, 0.9923449986,
        0.9992653086, 1.0084621558, 0.9835829683, 1.0085023660,
        0.9745113833, 0.9854326957, 0.9349576398, 0.9871390779
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_green = floatArray({
        0.0026494154, -0.0050175013, -0.0125472363, -0.0094554964,
        -0.0125260862, -0.0079170698, -0.0079955735, -0.0093559433,
        0.0654686120, 0.3957287552, 0.7524402230, 0.9637647869,
        0.9985443386, 0.9999297703, 0.9993908675, 0.9999437227,
        0.9993912181, 0.9991123731, 0.9601958488, 0.6318627934,
        0.2579740103, 0.0094014889, -0.0030798346, -0.0045230367,
        -0.0068933410, -0.0090352196, -0.0085913667, -0.0083690869,
        -0.0078685832, -0.0000083658, 0.0054301225, -0.0027745590
    });

    static constexpr std::array<Float, SMITS_SAMPLES> g_blue = floatArray({
        0.9920977147, 0.9887642606, 0.9953904074, 0.9952931735,
        0.9918144741, 1.0002584040, 0.9996847844, 0.9998812077,
        0.9850401215, 0.7902984905, 0.5608219862, 0.3313345851,
        0.1369241084, 0.0189149066, -0.0000051130, -0.0004239549,
        -0.0004193459, 0.0017473028, 0.0037999160, -0.0005510147,
        -0.0000437167, 0.0075874502, 0.0257956508, 0.0381683765,
        0.0494895864, 0.0495959923, 0.0498148195, 0.0398409111,
        0.0305010249, 0.0212430548, 0.0069596532, 0.0041733649
    });

    // The reciprocal of the white basis spectrum's largest sample: rgbToReflectance's scale, under which no basis
    // spectrum exceeds 1 (the others peak lower than white), so neither does a sum of them for RGB values up to 1
    static const Float g_reflectanceScale = One<Float>() / std::ranges::max(g_white);

    [[nodiscard]] static TableCoordinates smitsCoordinates(const Float8& wavelengths) noexcept
    {
        return tableCoordinates(
            wavelengths, SMITS_LAMBDA_MIN,
            (SMITS_LAMBDA_MAX - SMITS_LAMBDA_MIN) / static_cast<Float>(SMITS_SAMPLES - 1), SMITS_SAMPLES
        );
    }

    // The scale of D65 under which the light of white (Smits' white times D65 and g_reflectanceScale) has luminance 1:
    // spectrumToXYZ's Y averaged over the hero wavelengths of one wavelength step, 1 nm apart, which together sample
    // the visible range evenly
    [[nodiscard]] static Float illuminantScale() noexcept
    {
        constexpr auto Steps = 50;
        auto luminance = Zero<Float8>();
        auto yBarSum = Zero<Float8>();
        for (auto step = 0; step < Steps; ++step)
        {
            const auto wavelengths =
                wavelengthsAt(LAMBDA_MIN + DELTA_LAMBDA * static_cast<Float>(step) / static_cast<Float>(Steps));
            const auto yBar = cmfAt(wavelengths).yBar;
            const auto white = lookupTable(g_white.data(), smitsCoordinates(wavelengths)) * Float8(g_reflectanceScale);
            luminance = multiplyAdd(white * illuminantAt(Illuminant::D65, wavelengths), yBar, luminance);
            yBarSum += yBar;
        }
        return horizontalSum(yBarSum) / horizontalSum(luminance) * g_reflectanceScale;
    }

    SmitsBasis smitsBasisAt(const Float8& wavelengths) noexcept
    {
        static const auto Scale = illuminantScale();
        const auto coordinates = smitsCoordinates(wavelengths);
        return SmitsBasis{
            lookupTable(g_white.data(), coordinates),
            lookupTable(g_cyan.data(), coordinates),
            lookupTable(g_magenta.data(), coordinates),
            lookupTable(g_yellow.data(), coordinates),
            lookupTable(g_red.data(), coordinates),
            lookupTable(g_green.data(), coordinates),
            lookupTable(g_blue.data(), coordinates),
            illuminantAt(Illuminant::D65, wavelengths) * Float8(Scale)
        };
    }

    namespace
    {
        // By the bits of r <= g, g <= b and b <= r: the secondary colour opposite the least channel and the primary of
        // the greatest one. Of equal channels either will do: their difference weighs it with 0.
        using BasisMember = Float8 SmitsBasis::*;
        constexpr BasisMember Secondaries[8] = {
            &SmitsBasis::yellow, &SmitsBasis::cyan,   &SmitsBasis::magenta, &SmitsBasis::cyan,
            &SmitsBasis::yellow, &SmitsBasis::yellow, &SmitsBasis::magenta, &SmitsBasis::cyan,
        };
        constexpr BasisMember Primaries[8] = {
            &SmitsBasis::red, &SmitsBasis::green, &SmitsBasis::blue, &SmitsBasis::blue,
            &SmitsBasis::red, &SmitsBasis::green, &SmitsBasis::red,  &SmitsBasis::blue,
        };
    }

    Float8 rgbToSpectrum(const Float4& rgb, const SmitsBasis& basis) noexcept
    {
        // Black is common (most surfaces neither emit nor transmit) and needs no basis weighting.
        if (allTrue3(rgb == Zero<Float4>()))
        {
            return Zero<Float8>();
        }

        // Smits: white weighed by the least channel, the secondary colour opposite it by the middle one's distance
        // from it, the greatest one's primary by its distance from the middle one. The three sorted in lanes and the
        // two spectra looked up by the channels' order: the same values as a tree of branches over the six orders,
        // in 2.3 to 2.7 ns against 4.9 to 7.8 ns for a scene's colours (2.6 to 2.8 ns against 2.2 to 2.3 ns where a
        // quarter of them is black or grey, which the branches predict).
        const auto next = yzxw(rgb);
        const auto lower = xxxx(min(rgb, next));
        const auto upper = xxxx(max(rgb, next));
        const auto blue = zzzz(rgb);
        const auto least = min(lower, blue);
        const auto middle = max(lower, min(upper, blue));
        const auto greatest = max(upper, blue);
        const auto order = static_cast<UInt_32>(isNegative(rgb <= next)) & 7u;

        const auto w1 = Float8(least, least);
        const auto w2 = Float8(middle - least, middle - least);
        const auto w3 = Float8(greatest - middle, greatest - middle);
        const auto s =
            multiplyAdd(w3, basis.*Primaries[order], multiplyAdd(w2, basis.*Secondaries[order], w1 * basis.white));
        return max(Zero<Float8>(), s);
    }

    Float8 rgbToSpectrum(const Float4& rgb, const Float8& wavelengths) noexcept
    {
        return rgbToSpectrum(rgb, smitsBasisAt(wavelengths));
    }

    Float8 rgbToReflectance(const Float4& rgb, const SmitsBasis& basis) noexcept
    {
        return min(One<Float8>(), rgbToSpectrum(rgb, basis) * Float8(g_reflectanceScale));
    }

    Float8 rgbToIlluminant(const Float4& rgb, const SmitsBasis& basis) noexcept
    {
        return rgbToSpectrum(rgb, basis) * basis.illuminant;
    }
}
