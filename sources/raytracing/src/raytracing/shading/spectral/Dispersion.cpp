#include "raytracing/shading/spectral/Dispersion.h"

#include "raytracing/common/float_array.h"

#include <vectorization.h>

#include <array>
#include <limits>

namespace raytracer::spectral
{
    namespace
    {
        // A Sellmeier law's terms: B_i, then C_i (square micrometres), refractiveindex.info's coefficients (diamond's
        // formula 1 squared into C)
        struct SellmeierTerms
        {
            std::array<Float, 4> b;
            std::array<Float, 4> c;
        };

        // In Glass's order
        constexpr std::array<SellmeierTerms, 5> Glasses{
            // N-BK7
            SellmeierTerms{
                floatArray({1.03961212, 0.231792344, 1.01046945, 0.0}),
                floatArray({0.00600069867, 0.0200179144, 103.560653, 0.0})
            },
            // F2
            SellmeierTerms{
                floatArray({1.34533359, 0.209073176, 0.937357162, 0.0}),
                floatArray({0.00997743871, 0.0470450767, 111.886764, 0.0})
            },
            // SF11
            SellmeierTerms{
                floatArray({1.73848403, 0.311168974, 1.17490871, 0.0}),
                floatArray({0.0136068604, 0.0615960463, 121.922711, 0.0})
            },
            // water at 20 degrees Celsius
            SellmeierTerms{
                floatArray({5.684027565E-1, 1.726177391E-1, 2.086189578E-2, 1.130748688E-1}),
                floatArray({5.101829712E-3, 1.821153936E-2, 2.620722293E-2, 1.069792721E1})
            },
            // diamond: C = 0.1750^2 and 0.1060^2
            SellmeierTerms{floatArray({0.3306, 4.3356, 0.0, 0.0}), floatArray({0.030625, 0.011236, 0.0, 0.0})},
        };

        constexpr auto NanometresPerMicrometre = static_cast<Float>(1000);

        // 1 / lambda^2 of a wavelength in nm, lambda in micrometres
        [[nodiscard]] Float inverseSquare(const Float wavelength) noexcept
        {
            const auto lambda = wavelength / NanometresPerMicrometre;
            return One<Float>() / (lambda * lambda);
        }

        // Cauchy's curve per the Abbe number's inverse at the ends of the visible range: (1 / lambda^2 - 1 / lambda_d^2)
        // / (1 / lambda_F^2 - 1 / lambda_C^2), above 0 at the short end, its negative at the long end
        struct CauchyEnds
        {
            Float shortEnd;
            Float longEnd;
        };

        [[nodiscard]] CauchyEnds cauchyEnds() noexcept
        {
            const auto d = inverseSquare(Dispersion::LambdaD);
            const auto fc = inverseSquare(Dispersion::LambdaF) - inverseSquare(Dispersion::LambdaC);
            return {(inverseSquare(LAMBDA_MIN) - d) / fc, (d - inverseSquare(LAMBDA_MAX)) / fc};
        }

        // The indices n_d at which a law's curve keeps every visible index above 0 (n = n_d (1 + c) - c): above
        // c / (1 + c) of the short end's c (above 0), and below that of the long end's where it is below -1
        [[nodiscard]] Float2 domainOf(const Float shortCurve, const Float longCurve) noexcept
        {
            return Float2(
                shortCurve / (One<Float>() + shortCurve),
                longCurve < NegativeOne<Float>() ? longCurve / (One<Float>() + longCurve)
                                                 : std::numeric_limits<Float>::infinity()
            );
        }

        // n at the squared wavelengths (square micrometres) of a Sellmeier law, its terms in the lanes of b and c
        template <typename Vector>
        [[nodiscard]] Vector sellmeier(
            const std::array<Float, 4>& b, const std::array<Float, 4>& c, const Vector& lambdaSquared
        ) noexcept
        {
            auto sum = One<Vector>();
            for (auto term = Zero<ASizeT>(); term < 4; ++term)
            {
                sum += Vector(b[term]) * lambdaSquared / (lambdaSquared - Vector(c[term]));
            }
            return sqrt(sum);
        }
    }

    Dispersion::Dispersion() noexcept
        : law(Law::None), cauchyScale(), b(), c(), sellmeierD(One<Float>()), rcpSellmeierD(),
          domain(Zero<Float>(), std::numeric_limits<Float>::infinity())
    {
    }

    void Dispersion::setDomain() noexcept
    {
        // the curve itself at the ends: the indices of n_d = 2
        const auto ends = Float4(LAMBDA_MIN, LAMBDA_MAX, LAMBDA_MIN, LAMBDA_MAX);
        const auto curve = indicesAt(Two<Float>(), Float8(ends, ends)) - Two<Float8>();
        domain = domainOf(curve[0], curve[1]);
    }

    Dispersion Dispersion::abbe(const Float abbeNumber) noexcept
    {
        auto dispersion = Dispersion();
        if (abbeNumber > Zero<Float>())
        {
            const auto f = LambdaF / NanometresPerMicrometre;
            const auto c = LambdaC / NanometresPerMicrometre;
            dispersion.law = Law::Cauchy;
            dispersion.cauchyScale = One<Float>() / (abbeNumber * (One<Float>() / (f * f) - One<Float>() / (c * c)));
            dispersion.setDomain();
        }
        return dispersion;
    }

    Dispersion Dispersion::of(const Glass glass) noexcept
    {
        const auto& terms = Glasses[static_cast<ASizeT>(glass)];
        auto dispersion = Dispersion();
        dispersion.law = Law::Sellmeier;
        dispersion.b = terms.b;
        dispersion.c = terms.c;
        const auto d = LambdaD / NanometresPerMicrometre;
        dispersion.sellmeierD = x(sellmeier(dispersion.b, dispersion.c, Float4(d * d)));
        dispersion.rcpSellmeierD = One<Float>() / (dispersion.sellmeierD - One<Float>());
        dispersion.setDomain();
        return dispersion;
    }

    Float Dispersion::indexOf(const Glass glass) noexcept
    {
        return of(glass).sellmeierD;
    }

    Float Dispersion::abbeNumberOf(const Glass glass) noexcept
    {
        const auto dispersion = of(glass);
        const auto nd = dispersion.sellmeierD;
        // the F line's index in lane 0, the C line's in lane 1
        const auto indices = dispersion.indicesAt(
            nd, Float8(Float4(LambdaF, LambdaC, LambdaD, LambdaD), Float4(LambdaD))
        );
        return (nd - One<Float>()) / (indices[0] - indices[1]);
    }

    // n(lambda) = n_d + (n_d - 1) curve(lambda) / V: above 1, the long end's index n_d - (n_d - 1) longEnd / V is above
    // 0 where V > (n_d - 1) longEnd / n_d; below 1, the short end's n_d - (1 - n_d) shortEnd / V where
    // V > (1 - n_d) shortEnd / n_d
    Float Dispersion::leastAbbeNumber(const Float nd) noexcept
    {
        const auto [shortEnd, longEnd] = cauchyEnds();
        return max((nd - One<Float>()) * longEnd, (One<Float>() - nd) * shortEnd) / nd;
    }

    // the bounds of leastAbbeNumber solved for n_d: n_d (V + shortEnd) > shortEnd, n_d (longEnd - V) < longEnd
    Float2 Dispersion::indexRangeOf(const Float abbeNumber) noexcept
    {
        const auto [shortEnd, longEnd] = cauchyEnds();
        return Float2(
            shortEnd / (abbeNumber + shortEnd),
            abbeNumber < longEnd ? longEnd / (longEnd - abbeNumber) : std::numeric_limits<Float>::infinity()
        );
    }

    bool Dispersion::disperses() const noexcept
    {
        return law != Law::None;
    }

    bool Dispersion::keepsIndicesPositive(const Float nd) const noexcept
    {
        return nd > x(domain) && nd < y(domain);
    }

    Float2 Dispersion::indexRange() const noexcept
    {
        return domain;
    }

    SpectralVector Dispersion::indicesAt(const Float nd, const Float8& wavelengths) const noexcept
    {
        const auto lambda = wavelengths / Float8(NanometresPerMicrometre);
        const auto lambdaSquared = lambda * lambda;
        auto curve = Zero<Float8>();
        if (law == Law::Cauchy)
        {
            // (1 / lambda^2 - 1 / lambda_d^2) / (V_d (1 / lambda_F^2 - 1 / lambda_C^2))
            const auto d = LambdaD / NanometresPerMicrometre;
            curve = (One<Float8>() / lambdaSquared - Float8(One<Float>() / (d * d))) * Float8(cauchyScale);
        }
        else if (law == Law::Sellmeier)
        {
            curve = (sellmeier(b, c, lambdaSquared) - Float8(sellmeierD)) * Float8(rcpSellmeierD);
        }
        return Float8(nd) + Float8(nd - One<Float>()) * curve;
    }
}
