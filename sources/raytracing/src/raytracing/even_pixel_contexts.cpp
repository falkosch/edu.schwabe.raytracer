#include "raytracing/even_pixel_contexts.h"
#include "../stdafx.h"

#include "raytracing/ATrousDenoiser.h"
#include "raytracing/pixel_context.h"

#include <algorithm>
#include <limits>

namespace raytracer
{
    namespace
    {
        // the pixels compared with each other: a block of a tile, a vector per row
        constexpr ASizeT Side = Float8::SIZE;

        // Two pixels lie on one surface up to these squared distances of their normals and albedos, and up to a depth
        // difference of so many of the pixel's depth gradients along the way between them plus this share of its depth
        constexpr auto NormalDistance = static_cast<Float>(0.1);
        constexpr auto AlbedoDistance = static_cast<Float>(0.02);
        constexpr auto DepthSpreads = static_cast<Float>(2);
        constexpr auto DepthShare = static_cast<Float>(0.01);

        // A pixel counts with at most this many times the mean light: a lamp's line lies in three contexts of eight or
        // more, more light than that is a speck, whose context isn't as bright. The mean falls with what doesn't count:
        // it is taken a few times
        constexpr auto MostOfMean = static_cast<Float>(4);
        constexpr auto Limitings = 3;

        // A component of a block's pixels, row by row: a row as a vector, a pixel in every lane
        struct Component
        {
            alignas(YMM_ALIGNMENT) Float values[Side * Side];

            [[nodiscard]] Float8 row(const ASizeT row) const noexcept
            {
                return Float8(values + row * Side);
            }

            [[nodiscard]] Float8 pixel(const ASizeT index) const noexcept
            {
                return Float8(values[index]);
            }
        };

        // Three of them: a colour or a normal
        struct Components
        {
            Component x;
            Component y;
            Component z;

            void set(const ASizeT index, const Float4& value) noexcept
            {
                x.values[index] = vectorization::x(value);
                y.values[index] = vectorization::y(value);
                z.values[index] = vectorization::z(value);
            }

            [[nodiscard]] Float3x8 row(const ASizeT row) const noexcept
            {
                return Float3x8(x.row(row), y.row(row), z.row(row));
            }

            [[nodiscard]] Float3x8 pixel(const ASizeT index) const noexcept
            {
                return Float3x8(x.pixel(index), y.pixel(index), z.pixel(index));
            }
        };

        // The pixels of a block of columns x rows; the lanes beyond its columns are its last one again
        struct Block
        {
            ASizeT columns;
            ASizeT rows;
            Components color;
            Components normal;
            Components albedo;
            Component luminance;
            Component depth;
            // the depth's smaller difference to a pixel beside it in the block
            Component slopeX;
            Component slopeY;
            Component context;

            Block(
                const HDRImage& image, const HDRImage& guides, const HDRImage& albedos, const Size2& start,
                const ASizeT columnsIn, const ASizeT rowsIn, const ASizeT contexts
            ) noexcept
                : columns(columnsIn), rows(rowsIn)
            {
                const auto width = x(image.getResolution());
                for (auto row = Zero<ASizeT>(); row < rows; ++row)
                {
                    for (auto lane = Zero<ASizeT>(); lane < Side; ++lane)
                    {
                        const auto pixel = start + Size2(std::min(lane, columns - One<ASizeT>()), row);
                        const auto index = y(pixel) * width + x(pixel);
                        const auto at = row * Side + lane;
                        auto guide = guides[index];
                        auto surface = albedos[index];
                        ATrousDenoiser::meanGuides(guide, surface);
                        // (a pixel that is no number counts as black, as for the denoiser)
                        const auto rgb = zeroW(image[index]);
                        const auto usable = allTrue(rgb - rgb == Zero<Float4>());
                        color.set(at, usable ? rgb : Zero<Float4>());
                        normal.set(at, guide);
                        albedo.set(at, surface);
                        depth.values[at] = w(guide);
                        luminance.values[at] =
                            usable ? std::max(luminanceOf(rgb), Zero<Float>()) : Zero<Float>();
                        context.values[at] = static_cast<Float>(pixelContext(pixel, contexts));
                    }
                }
                for (auto row = Zero<ASizeT>(); row < rows; ++row)
                {
                    for (auto lane = Zero<ASizeT>(); lane < Side; ++lane)
                    {
                        const auto at = row * Side + lane;
                        slopeX.values[at] = slopeAt(at, lane, columns, One<ASizeT>());
                        slopeY.values[at] = slopeAt(at, row, rows, Side);
                    }
                }
            }

        private:
            [[nodiscard]] static Float luminanceOf(const Float4& rgb) noexcept
            {
                return dot3(rgb, Float4(
                    static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>()
                ));
            }

            // place: the pixel's along a line of count pixels, the step apart in the values
            [[nodiscard]] Float
            slopeAt(const ASizeT at, const ASizeT place, const ASizeT count, const ASizeT step) const noexcept
            {
                auto slope = std::numeric_limits<Float>::max();
                if (place > Zero<ASizeT>())
                {
                    slope = std::abs(depth.values[at] - depth.values[at - step]);
                }
                if (place + One<ASizeT>() < count)
                {
                    slope = std::min(slope, std::abs(depth.values[at + step] - depth.values[at]));
                }
                return slope < std::numeric_limits<Float>::max() ? slope : Zero<Float>();
            }
        };

        // Which of the row's pixels lie on one surface with each of the block's: 1 or 0 per lane, a vector per pixel
        struct SameSurface
        {
            Float8 weights[Side * Side];
            Float8 count = Zero<Float8>();

            SameSurface(const Block& block, const ASizeT row) noexcept
            {
                const auto normal = block.normal.row(row);
                const auto albedo = block.albedo.row(row);
                const auto depth = block.depth.row(row);
                const auto slopeX = block.slopeX.row(row) * Float8(DepthSpreads);
                const auto slopeY = block.slopeY.row(row) * Float8(DepthSpreads);
                const auto lanes = Float8(0, 1, 2, 3, 4, 5, 6, 7);
                for (auto other = Zero<ASizeT>(); other < block.rows; ++other)
                {
                    const auto rowsApart = static_cast<Float>(other > row ? other - row : row - other);
                    const auto expected = multiplyAdd(slopeY, Float8(rowsApart), depth * Float8(DepthShare));
                    for (auto column = Zero<ASizeT>(); column < block.columns; ++column)
                    {
                        const auto index = other * Side + column;
                        const auto normals = block.normal.pixel(index) - normal;
                        const auto albedos = block.albedo.pixel(index) - albedo;
                        const auto columnsApart = vectorization::abs(lanes - Float8(static_cast<Float>(column)));
                        const auto same = (dot(normals, normals) <= Float8(NormalDistance))
                            & (dot(albedos, albedos) <= Float8(AlbedoDistance))
                            & (vectorization::abs(block.depth.pixel(index) - depth)
                                <= multiplyAdd(slopeX, columnsApart, expected));
                        weights[index] = select(same, One<Float8>(), Zero<Float8>());
                        count += weights[index];
                    }
                }
            }
        };

        // The most light with which a pixel counts, for each of the row's pixels
        [[nodiscard]] Float8 limitOf(const Block& block, const SameSurface& surface) noexcept
        {
            auto limit = Float8(std::numeric_limits<Float>::max());
            for (auto pass = 0; pass < Limitings; ++pass)
            {
                auto light = Zero<Float8>();
                for (auto row = Zero<ASizeT>(); row < block.rows; ++row)
                {
                    for (auto column = Zero<ASizeT>(); column < block.columns; ++column)
                    {
                        const auto index = row * Side + column;
                        light = multiplyAdd(min(block.luminance.pixel(index), limit), surface.weights[index], light);
                    }
                }
                limit = max(
                    Float8(MostOfMean) * light / surface.count, Float8(std::numeric_limits<Float>::min())
                );
            }
            return limit;
        }

        // The row's pixels without their contexts' pattern, a component: scaled where the light of the context's
        // pixels allows it, so that the darker ones among them stay dark, and shifted by the rest
        [[nodiscard]] Float8 evened(const Float8& values, const Float8& mean, const Float8& contextMean) noexcept
        {
            const auto scale = select(
                (mean > Zero<Float8>()) & (contextMean > Zero<Float8>()),
                clamp(mean / contextMean, Half<Float8>(), Two<Float8>()), One<Float8>()
            );
            // (not below 0 by the shift: a shadow beside a line's light)
            return max(values * scale + (mean - contextMean * scale), min(values, Zero<Float8>()));
        }
    }

    void evenPixelContexts(
        const HDRImage& image, const HDRImage& guides, const HDRImage& albedos, const Size2& tileStart,
        const Size2& tileExtent, const ASizeT contexts, HDRImage& shown
    ) noexcept
    {
        const auto width = x(image.getResolution());
        for (auto top = Zero<ASizeT>(); top < y(tileExtent); top += Side)
        {
            for (auto left = Zero<ASizeT>(); left < x(tileExtent); left += Side)
            {
                const auto start = tileStart + Size2(left, top);
                const auto block = Block(
                    image, guides, albedos, start, std::min(x(tileExtent) - left, Side),
                    std::min(y(tileExtent) - top, Side), contexts
                );
                for (auto row = Zero<ASizeT>(); row < block.rows; ++row)
                {
                    const auto surface = SameSurface(block, row);
                    const auto limit = limitOf(block, surface);
                    // the light of all of the surface's pixels and of those of the pixel's context
                    const auto context = block.context.row(row);
                    auto all = Float3x8(Zero<Float8>(), Zero<Float8>(), Zero<Float8>());
                    auto ofContext = all;
                    auto contextCount = Zero<Float8>();
                    for (auto other = Zero<ASizeT>(); other < block.rows; ++other)
                    {
                        for (auto column = Zero<ASizeT>(); column < block.columns; ++column)
                        {
                            const auto index = other * Side + column;
                            const auto& weights = surface.weights[index];
                            const auto counted = weights * (limit / max(block.luminance.pixel(index), limit));
                            const auto isContext = block.context.pixel(index) == context;
                            const auto color = block.color.pixel(index);
                            all = multiplyAdd(color, counted, all);
                            ofContext = multiplyAdd(color, select(isContext, counted, Zero<Float8>()), ofContext);
                            contextCount += select(isContext, weights, Zero<Float8>());
                        }
                    }
                    const auto mean = all / surface.count;
                    const auto contextMean = ofContext / contextCount;
                    const auto color = block.color.row(row);
                    const auto result = Float3x8(
                        evened(color.soaX, mean.soaX, contextMean.soaX),
                        evened(color.soaY, mean.soaY, contextMean.soaY),
                        evened(color.soaZ, mean.soaZ, contextMean.soaZ)
                    );
                    const auto first = (y(start) + row) * width + x(start);
                    for (auto lane = Zero<ASizeT>(); lane < block.columns; ++lane)
                    {
                        shown[first + lane] =
                            blend<false, false, false, true>(convert<Float4>(aos(result, lane)), image[first + lane]);
                    }
                }
            }
        }
    }
}
