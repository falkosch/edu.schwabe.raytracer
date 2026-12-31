#include "raytracing/shading/LightShade.h"
#include "../../stdafx.h"

#include <shading/tangent_frame.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace raytracer
{
    namespace
    {
        constexpr auto Middle = static_cast<Float>(LightShade::Resolution / 2);

        // Places along a side of the map, in texels, folded back into it at its edges: 0 to its resolution
        [[nodiscard]] Float4 mirrored(const Float4& along) noexcept
        {
            constexpr auto Period = static_cast<Float>(2 * LightShade::Resolution);
            const auto within = along - floor(along * Float4(One<Float>() / Period)) * Float4(Period);
            return min(within, Float4(Period) - within);
        }
    }

    LightShade::LightShade(const Float4& direction, const Float texel, Passed passed, const Float below)
        : shares(Resolution * Resolution), average(Zero<Float>()), mapped(below), itself(std::move(passed))
    {
        const auto frame = shading::tangentFrame(direction);
        const auto u = normalize3(zeroW(OneX<Float4>() * frame));
        const auto v = normalize3(zeroW(OneY<Float4>() * frame));
        sideU = u * Float4(One<Float>() / texel);
        sideV = v * Float4(One<Float>() / texel);

        constexpr auto Blocks = static_cast<int>(Resolution / Float8::SIZE);
        std::array<Float, Resolution> sums{};
#pragma omp parallel for schedule(dynamic, 8)
        for (auto row = 0; row < static_cast<int>(Resolution); ++row)
        {
            const auto across = v * Float4((static_cast<Float>(row) + Half<Float>() - Middle) * texel);
            auto sum = Zero<Float8>();
            for (auto block = 0; block < Blocks; ++block)
            {
                const auto columns = Float8(static_cast<Float>(block * static_cast<int>(Float8::SIZE)) - Middle)
                    + Float8(
                        static_cast<Float>(0.5), static_cast<Float>(1.5), static_cast<Float>(2.5),
                        static_cast<Float>(3.5), static_cast<Float>(4.5), static_cast<Float>(5.5),
                        static_cast<Float>(6.5), static_cast<Float>(7.5)
                    );
                const auto along = columns * Float8(texel);
                const auto share = itself(Float3x8(
                    multiplyAdd(along, Float8(x(u)), Float8(x(across))),
                    multiplyAdd(along, Float8(y(u)), Float8(y(across))),
                    multiplyAdd(along, Float8(z(u)), Float8(z(across)))
                ));
                store(
                    share, shares.data() + static_cast<ASizeT>(row) * Resolution
                        + static_cast<ASizeT>(block) * Float8::SIZE
                );
                sum += share;
            }
            sums[static_cast<ASizeT>(row)] = horizontalSum(sum);
        }
        for (const auto sum : sums)
        {
            average += sum / static_cast<Float>(Resolution * Resolution);
        }
    }

    Float LightShade::at(const Float4& point) const noexcept
    {
        // (a branch: only high hills reach there)
        if (y(point) > mapped)
        {
            return x1(itself(Float3x8(Float8(x(point)), Float8(y(point)), Float8(z(point)))));
        }
        // (both sides' places in the first two lanes)
        const auto places = blend<false, true, false, false>(dot3v(point, sideU), dot3v(point, sideV));
        const auto texels = clamp(
            mirrored(places + Float4(Middle)) - Half<Float4>(), Zero<Float4>(),
            Float4(static_cast<Float>(Resolution) - static_cast<Float>(1.001))
        );
        const auto first = floor(texels);
        const auto between = texels - first;
        const auto* const corner =
            shares.data() + static_cast<ASizeT>(y(first)) * Resolution + static_cast<ASizeT>(x(first));
        const auto values = Float4(corner[0], corner[1], corner[Resolution], corner[Resolution + 1]);
        const auto weightsU = select(
            Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()) > Half<Float4>(), xxxx(between),
            One<Float4>() - xxxx(between)
        );
        const auto weightsV = select(
            Float4(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>()) > Half<Float4>(), yyyy(between),
            One<Float4>() - yyyy(between)
        );
        return horizontalSum(values * weightsU * weightsV);
    }

    Float LightShade::mean() const noexcept
    {
        return average;
    }
}
