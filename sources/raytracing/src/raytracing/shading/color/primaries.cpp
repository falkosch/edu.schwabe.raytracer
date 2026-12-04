#include "raytracing/shading/color/primaries.h"

#include "raytracing/shading/color/color_matrix.h"

namespace raytracer::color
{
    // ITU-R BT.709 / IEC 61966-2-1 (sRGB primaries, D65 white)
    static const MFloat4x4 g_sRGBLinearToXYZ = colorMatrix({
        0.4124564, 0.3575761, 0.1804375,
        0.2126729, 0.7151522, 0.0721750,
        0.0193339, 0.1191920, 0.9503041
    });

    static const MFloat4x4 g_XYZToSRGBLinear = colorMatrix({
        3.2404542, -1.5371385, -0.4985314,
        -0.9692660, 1.8760108, 0.0415560,
        0.0556434, -0.2040259, 1.0572252
    });

    // ITU-R BT.2020 (Rec.2020 primaries, D65 white)
    static const MFloat4x4 g_Rec2020LinearToXYZ = colorMatrix({
        0.6369580, 0.1446169, 0.1688810,
        0.2627002, 0.6779981, 0.0593017,
        0.0000000, 0.0280727, 1.0609851
    });

    static const MFloat4x4 g_XYZToRec2020Linear = colorMatrix({
        1.7166512, -0.3556708, -0.2533663,
        -0.6666844, 1.6164812, 0.0157685,
        0.0176399, -0.0427706, 0.9421031
    });

    const MFloat4x4& sRGBLinearToXYZ() noexcept
    {
        return g_sRGBLinearToXYZ;
    }

    const MFloat4x4& XYZToSRGBLinear() noexcept
    {
        return g_XYZToSRGBLinear;
    }

    const MFloat4x4& Rec2020LinearToXYZ() noexcept
    {
        return g_Rec2020LinearToXYZ;
    }

    const MFloat4x4& XYZToRec2020Linear() noexcept
    {
        return g_XYZToRec2020Linear;
    }

    // Bradford cone response matrix
    static const MFloat4x4 g_Bradford = colorMatrix({
        0.8951, 0.2664, -0.1614,
        -0.7502, 1.7135, 0.0367,
        0.0389, -0.0685, 1.0296
    });

    static const MFloat4x4 g_BradfordInv = colorMatrix({
        0.9869929, -0.1470543, 0.1599627,
        0.4323053, 0.5183603, 0.0492912,
        -0.0085287, 0.0400428, 0.9684867
    });

    MFloat4x4 chromaticAdaptation(
        Float srcWhiteX, Float srcWhiteY,
        Float dstWhiteX, Float dstWhiteY
    ) noexcept
    {
        const auto srcXYZ = Float4{
            srcWhiteX / srcWhiteY, One<Float>(), (One<Float>() - srcWhiteX - srcWhiteY) / srcWhiteY, Zero<Float>()
        };
        const auto dstXYZ = Float4{
            dstWhiteX / dstWhiteY, One<Float>(), (One<Float>() - dstWhiteX - dstWhiteY) / dstWhiteY, Zero<Float>()
        };

        const auto srcCone = g_Bradford * srcXYZ;
        const auto dstCone = g_Bradford * dstXYZ;

        const auto scale = dstCone / srcCone;

        const auto diag = vectorization::scale(Identity<MFloat4x4>(), oneW(scale));

        return g_BradfordInv * diag * g_Bradford;
    }
}
