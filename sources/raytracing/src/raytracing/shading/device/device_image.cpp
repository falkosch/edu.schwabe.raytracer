#include "raytracing/shading/device/device_image.h"
#include "../../../stdafx.h"

#include "raytracing/shading/device/HaloKernel.h"
#include "raytracing/shading/device/RowFilter.h"
#include "raytracing/shading/device/SignalPlane.h"
#include "raytracing/shading/device/device_noise.h"

#include <algorithm>

namespace raytracer
{
    namespace
    {
        // A spot whose deviation is a smaller part of a pixel stays in it
        constexpr auto LeastBlur = static_cast<Float>(0.25);

        // Calls compute(row, first pixel's index, blocks) for each row, the index over whole blocks: the numbers that a
        // pixel's noise goes by
        template <typename Compute>
        void forEachRow(SignalPlane& plane, const Compute& compute)
        {
            const auto rows = static_cast<int>(plane.getHeight());
            const auto stride = plane.getBlocks() * Float8::SIZE;
#pragma omp parallel for
            for (int index = 0; index < rows; ++index)
            {
                const auto row = static_cast<ASizeT>(index);
                auto* const values = plane.row(row);
                for (auto block = Zero<ASizeT>(); block < plane.getBlocks(); ++block)
                {
                    compute(values[block], static_cast<UInt_32>(row * stride + block * Float8::SIZE), row, block);
                }
            }
        }

        // The plane with both its rows and its columns filtered
        [[nodiscard]] SignalPlane filtered(const SignalPlane& plane, const RowFilter& rows, const RowFilter& columns)
        {
            return columns(rows(plane).transposed()).transposed();
        }

        void blur(SignalPlane& plane, const Float deviation)
        {
            if (deviation >= LeastBlur)
            {
                plane = filtered(
                    plane, RowFilter::blur(plane.getHeight(), deviation), RowFilter::blur(plane.getWidth(), deviation)
                );
            }
        }

        // The flashes that the light makes: each an electron
        void countElectrons(SignalPlane& plane, const Float perSignal, const UInt_32 seed)
        {
            const auto electrons = Float8(perSignal);
            forEachRow(plane, [&](Float8& values, const UInt_32 index, ASizeT, ASizeT)
            {
                values = photonCounts(max(values, Zero<Float8>()) * electrons, seed, index) / electrons;
            });
        }

        void addNoise(SignalPlane& plane, const Float deviation, const UInt_32 seed)
        {
            forEachRow(plane, [&](Float8& values, const UInt_32 index, ASizeT, ASizeT)
            {
                values = multiplyAdd(normalNumbers(seed, index), Float8(deviation), values);
            });
        }

        // What a detector of so many pixels along the longer side sees
        void detect(SignalPlane& plane, const Float pixels, const Float noise, const UInt_32 seed)
        {
            const auto width = plane.getWidth();
            const auto height = plane.getHeight();
            const auto share = pixels / static_cast<Float>(std::max(width, height));
            if (!(share < One<Float>()))
            {
                // the image's pixels are means of several of the detector's
                addNoise(plane, noise / share, seed);
                return;
            }
            const auto fewer = [&share](const ASizeT count)
            {
                return std::max(static_cast<ASizeT>(std::lround(static_cast<Float>(count) * share)), One<ASizeT>());
            };
            const auto columns = fewer(width);
            const auto rows = fewer(height);
            plane = filtered(plane, RowFilter::average(height, rows), RowFilter::average(width, columns));
            addNoise(plane, noise, seed);
            plane = filtered(plane, RowFilter::interpolate(rows, height), RowFilter::interpolate(columns, width));
        }

        // Black outside a circle as wide as the shorter side, its edge a pixel wide
        void lookThroughWindow(SignalPlane& plane)
        {
            const auto lanes = Float8(0, 1, 2, 3, 4, 5, 6, 7) + Half<Float8>();
            const auto middle = Float2(static_cast<Float>(plane.getWidth()), static_cast<Float>(plane.getHeight()))
                * Half<Float2>();
            const auto radius = Float8(min(x(middle), y(middle)) + Half<Float>());
            forEachRow(plane, [&](Float8& values, UInt_32, const ASizeT row, const ASizeT block)
            {
                const auto across = Float8(static_cast<Float>(block * Float8::SIZE) - x(middle)) + lanes;
                const auto up = Float8(static_cast<Float>(row) + Half<Float>() - y(middle));
                const auto distance = sqrt(across * across + up * up);
                values = values * clamp(radius - distance, Zero<Float8>(), One<Float8>());
            });
        }
    }

    void deviceImage(
        const Float4* const image, Float4* const seen, const Size2& resolution, const DeviceLook& look,
        const UInt_32 seed
    )
    {
        const auto width = x(resolution);
        const auto height = y(resolution);
        if (width == Zero<ASizeT>() || height == Zero<ASizeT>())
        {
            return;
        }
        SignalPlane plane(width, height);
        // (a pixel's grey is its second component, for a gather by fours)
        constexpr auto Components = static_cast<Int8::ValueType>(2);
        const auto lanes = Int8(0, 1, 2, 3, 4, 5, 6, 7);
        const auto last = Int8(static_cast<Int8::ValueType>(width) - One<Int8::ValueType>());
        forEachRow(plane, [&](Float8& values, UInt_32, const ASizeT row, const ASizeT block)
        {
            const auto* const greys = reinterpret_cast<const Float*>(image + row * width) + 1;
            const auto columns = lanes + Int8(static_cast<Int8::ValueType>(block * Float8::SIZE));
            values = gather(greys, min(columns, last) << Components);
        });

        const auto side = static_cast<Float>(std::min(width, height));
        if (look.haloShare > Zero<Float>())
        {
            if (const auto halo = HaloKernel(look.haloRadius * side); halo.getReach() > Zero<ASizeT>())
            {
                plane = halo.scatter(plane, look.haloShare);
            }
        }
        blur(plane, look.lensBlur * static_cast<Float>(std::max(width, height)));
        if (look.electrons > Zero<Float>())
        {
            countElectrons(plane, look.electrons / (side * side), seed);
        }
        if (look.detectorPixels > Zero<Float>())
        {
            detect(plane, look.detectorPixels, look.noise, seed);
        }
        blur(plane, look.screenBlur * side);
        if (look.roundWindow)
        {
            lookThroughWindow(plane);
        }

        const auto rows = static_cast<int>(height);
#pragma omp parallel for
        for (int index = 0; index < rows; ++index)
        {
            const auto row = static_cast<ASizeT>(index);
            const auto* const values = reinterpret_cast<const Float*>(plane.row(row));
            for (auto column = Zero<ASizeT>(); column < width; ++column)
            {
                const auto pixel = row * width + column;
                seen[pixel] = blend<false, false, false, true>(Float4(values[column]), image[pixel]);
            }
        }
    }
}
