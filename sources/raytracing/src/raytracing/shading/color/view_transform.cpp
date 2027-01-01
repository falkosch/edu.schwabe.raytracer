#include "raytracing/shading/color/view_transform.h"

#include "raytracing/shading/color/color_matrix.h"

namespace raytracer::color
{
    static constexpr auto LOG2_E = static_cast<Float>(1.44269504088896340736);

    Float4 acesFilmic(const Float4& linearRGB) noexcept
    {
        const auto a = Float4{static_cast<Float>(2.51)};
        const auto b = Float4{static_cast<Float>(0.03)};
        const auto c = Float4{static_cast<Float>(2.43)};
        const auto d = Float4{static_cast<Float>(0.59)};
        const auto e = Float4{static_cast<Float>(0.14)};

        const auto clamped = max(linearRGB, Zero<Float4>());
        const auto numerator = clamped * (a * clamped + b);
        const auto denominator = clamped * (c * clamped + d) + e;

        return clamp(numerator / denominator, Zero<Float4>(), One<Float4>());
    }

    static const MFloat4x4 g_AgXInsetMatrix = colorMatrix({
        0.8424790622530940, 0.0784335999585498, 0.0792237451477643,
        0.0423282422610123, 0.8784686057793130, 0.0791661274605434,
        0.0423756549057051, 0.0784336050245193, 0.8791429738932040
    });

    // the inset matrix's inverse, to all its digits (three entries were another variant's, 3.5e-5 off)
    static const MFloat4x4 g_AgXOutsetMatrix = colorMatrix({
        1.1968790052498341, -0.0980208839760795, -0.0990297438247548,
        -0.0528968536541996, 1.1519031711960224, -0.0989611803809493,
        -0.0529716350431238, -0.0980434602365692, 1.1510736733788740
    });

    // The transform itself: channel by channel, so colors beyond its range lose their hue on the way to white. Two
    // colours at once, one per half
    [[nodiscard]] static Float8 agxBase(const Float8& clamped) noexcept
    {
        const auto inset = Float8(g_AgXInsetMatrix * lowerHalf(clamped), g_AgXInsetMatrix * upperHalf(clamped));

        // Vectorized log2 encoding via ln(x) * log2(e), clamped to [0,1]
        const auto logMin = Float8{static_cast<Float>(-12.47393)};
        const auto logMax = Float8{static_cast<Float>(4.02607)};
        const auto logRange = logMax - logMin;
        const auto logged =
            (log(max(inset, Float8{static_cast<Float>(1e-10)})) * Float8(LOG2_E) - logMin) / logRange;
        const auto logClamped = clamp(logged, Zero<Float8>(), One<Float8>());

        // 6th-degree polynomial sigmoid (Blender AgX-Base default contrast)
        const auto x2 = sqr(logClamped);
        const auto x4 = sqr(x2);
        const auto sigmoided = x4 * x2 * Float8(static_cast<Float>(15.5))
                               - x4 * logClamped * Float8(static_cast<Float>(40.14))
                               + x4 * Float8(static_cast<Float>(31.96))
                               - x2 * logClamped * Float8(static_cast<Float>(6.868))
                               + x2 * Float8(static_cast<Float>(0.4298))
                               + logClamped * Float8(static_cast<Float>(0.1191))
                               - Float8{static_cast<Float>(0.00232)};

        const auto result = Float8(g_AgXOutsetMatrix * lowerHalf(sigmoided), g_AgXOutsetMatrix * upperHalf(sigmoided));
        return clamp(result, Zero<Float8>(), One<Float8>());
    }

    Float4 agx(const Float4& linearRGB) noexcept
    {
        // the stops above display white over which a color goes from the transform's own towards the one of its hue,
        // and how far: all the way, a light is a flat patch of its color (as with Blender's Filmic); the transform
        // alone has lights from a few times white on nearly white, where Blender's scenes show them pale but tinted
        static constexpr auto HueStops = static_cast<Float>(2);
        static constexpr auto HueShare = static_cast<Float>(0.4);
        // the stops of luminance above display white from which, and over which, it goes on to white
        static constexpr auto WhiteFromStops = static_cast<Float>(3);
        static constexpr auto WhiteOverStops = static_cast<Float>(4);
        static constexpr auto DisplayGamma = static_cast<Float>(2.2);

        const auto clamped = max(linearRGB, Float4{static_cast<Float>(1e-10)});
        // the color's own proportions at the brightness the transform gives a grey of its brightest channel
        const auto brightest = max(max(clamped, yzxw(clamped)), zxyw(clamped));
        // the colour and that grey through the transform in the halves of one vector: one logarithm and one
        // polynomial for two
        const auto bases = agxBase(Float8(clamped, brightest));
        const auto base = lowerHalf(bases);
        const auto kept = pow(clamped / brightest, reciprocal(DisplayGamma)) * upperHalf(bases);

        // a light much brighter than white is white to a camera and to the eye: back to the transform's own, which
        // is white there, by the luminance, so that lights of one brightness and any color go white together
        const auto weights =
            Float4(static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>());
        const auto luminance = Float4(dot3(clamped, weights));
        // the brightest channel's and the luminance's logarithms by one call
        const auto logarithms = log(Float8(brightest, luminance));
        const auto hue =
            clamp(lowerHalf(logarithms) * (LOG2_E / HueStops), Zero<Float4>(), One<Float4>()) * HueShare;
        const auto white = clamp(
            (upperHalf(logarithms) * LOG2_E - Float4(WhiteFromStops)) / WhiteOverStops, Zero<Float4>(), One<Float4>()
        );
        return clamp(base + (kept - base) * hue * (One<Float4>() - white), Zero<Float4>(), One<Float4>());
    }

    void agx(const Float4* const linearRGB, Float4* const displayed, const ASizeT count, const Float4& scale) noexcept
    {
        const auto floor = Float8{static_cast<Float>(1e-10)};
        auto i = Zero<ASizeT>();
        for (; i + One<ASizeT>() < count; i += Two<ASizeT>())
        {
            const auto first = linearRGB[i] * scale;
            const auto second = linearRGB[i + One<ASizeT>()] * scale;
            const auto clamped = max(Float8(first, second), floor);
            // Below white in every channel, a colour's hue share is 0 (the logarithm of its brightest channel isn't
            // positive) and it is the transform's own: two of them in the halves of one vector, without the grey's
            // transform, the power and the second logarithm. A branch: most pixels of most images take it, 10 ns
            // for a pixel's 48 (2 million colours, MSVC; clang-cl 8 for 40); no number compares false and takes
            // the other
            if (allTrue(clamped < One<Float8>()))
            {
                const auto bases = agxBase(clamped);
                displayed[i] = lowerHalf(bases);
                displayed[i + One<ASizeT>()] = upperHalf(bases);
            }
            else
            {
                displayed[i] = agx(first);
                displayed[i + One<ASizeT>()] = agx(second);
            }
        }
        if (i < count)
        {
            displayed[i] = agx(linearRGB[i] * scale);
        }
    }

    // IEC 61966-2-1 sRGB OETF: linear -> sRGB (piecewise, vectorized)
    Float4 srgbEncode(const Float4& linear) noexcept
    {
        const auto threshold = Float4{static_cast<Float>(0.0031308)};
        const auto lowBranch = linear * static_cast<Float>(12.92);
        const auto highBranch = pow(linear, reciprocal(static_cast<Float>(2.4))) * static_cast<Float>(1.055)
                                - Float4{static_cast<Float>(0.055)};

        const auto mask = linear <= threshold;
        const auto result = select(mask, lowBranch, highBranch);
        return zeroW(result) + OneW<Float4>() * linear;
    }

    // IEC 61966-2-1 sRGB EOTF: sRGB -> linear (piecewise, vectorized)
    Float4 srgbDecode(const Float4& encoded) noexcept
    {
        const auto threshold = Float4{static_cast<Float>(0.04045)};
        const auto lowBranch = encoded / static_cast<Float>(12.92);
        const auto highBranch =
            pow((encoded + Float4{static_cast<Float>(0.055)}) / static_cast<Float>(1.055), static_cast<Float>(2.4));

        const auto mask = encoded <= threshold;
        const auto result = select(mask, lowBranch, highBranch);
        return zeroW(result) + OneW<Float4>() * encoded;
    }
}
