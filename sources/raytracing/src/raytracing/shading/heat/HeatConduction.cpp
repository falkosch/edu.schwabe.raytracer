#include "raytracing/shading/heat/HeatConduction.h"
#include "../../../stdafx.h"

#include <complex>

namespace raytracer
{
    // exp(x^2) erfc(x) for x from 0 on, within 1.2e-7 of it: Numerical Recipes' Chebyshev fit (Press et al., erfcc)
    [[nodiscard]] static Float8 scaledErfc(const Float8& x) noexcept
    {
        const auto t = One<Float8>() / (One<Float8>() + Half<Float8>() * x);
        auto exponent = Float8(static_cast<Float>(0.17087277));
        for (const auto coefficient : {-0.82215223, 1.48851587, -1.13520398, 0.27886807, -0.18628806, 0.09678418,
                                       0.37409196, 1.00002368, -1.26551223})
        {
            exponent = multiplyAdd(exponent, t, Float8(static_cast<Float>(coefficient)));
        }
        return t * exp(exponent);
    }

    bool HeatConduction::conducts() const noexcept
    {
        return conductivity > Zero<Float>() && capacity > Zero<Float>() && thickness > Zero<Float>();
    }

    Float HeatConduction::diffusivity() const noexcept
    {
        return capacity > Zero<Float>() ? conductivity / capacity : Zero<Float>();
    }

    Float8 HeatConduction::delays(const Float8& shares, const Float losses) const noexcept
    {
        constexpr auto FourPerPi = static_cast<Float>(1.2732395447);
        constexpr auto TwoPerRootPi = static_cast<Float>(1.1283791671);
        const auto left = One<Float8>() - shares;
        // the inverse of erfcx's closed bound 2 / (sqrt(pi) (x + sqrt(x^2 + 4 / pi))), 5 % from it at most and ever
        // closer for large x, and a step of Newton's from there, but where the slope is a difference of ever closer
        // numbers
        const auto a = Float8(TwoPerRootPi) / left;
        const auto bound = max((a - Float8(FourPerPi) / a) * Half<Float8>(), Zero<Float8>());
        const auto scaled = scaledErfc(bound);
        const auto slope = Two<Float8>() * bound * scaled - Float8(TwoPerRootPi);
        constexpr auto Close = static_cast<Float>(20);
        const auto root = select(
            bound < Float8(Close), max(bound - (scaled - left) / slope, Zero<Float8>()), bound
        );
        const auto deep = sqr(root) * Float8(conductivity * capacity / (losses * losses));
        if (!(thickness < std::numeric_limits<Float>::max()))
        {
            return deep;
        }
        const auto whole = log(left) * Float8(-capacity * thickness / losses);
        return min(deep, whole);
    }

    Float8 HeatConduction::spreads(const Float8& seconds) const noexcept
    {
        return sqrt(seconds * Float8(Two<Float>() * diffusivity()));
    }

    Float2 HeatConduction::response(const Float angularFrequency, const Float losses) const noexcept
    {
        if (!conducts() || !(losses > Zero<Float>()))
        {
            return OneX<Float2>();
        }
        using Complex = std::complex<double>;
        const auto rootOfFrequency = std::sqrt(Complex(0.0, static_cast<double>(angularFrequency)));
        const auto effusivity = std::sqrt(static_cast<double>(conductivity) * static_cast<double>(capacity));
        auto inwards = effusivity * rootOfFrequency;
        if (thickness < std::numeric_limits<Float>::max())
        {
            // (a hyperbolic tangent is 1 from about here, and its exponentials overflow far beyond)
            constexpr auto Deep = 20.0;
            const auto depth =
                rootOfFrequency * static_cast<double>(thickness) / std::sqrt(static_cast<double>(diffusivity()));
            inwards *= depth.real() < Deep ? std::tanh(depth) : Complex(1.0);
        }
        const auto response = 1.0 / (1.0 + inwards / static_cast<double>(losses));
        return Float2(static_cast<Float>(response.real()), static_cast<Float>(-response.imag()));
    }

    Float HeatConduction::farShare(const Float losses) const noexcept
    {
        if (!conducts() || !(thickness < std::numeric_limits<Float>::max()))
        {
            return Zero<Float>();
        }
        const auto through = conductivity / thickness;
        return through / (losses + Two<Float>() * through);
    }
}
