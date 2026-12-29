#include "raytracing_tests.h"

#include <raytracing/shading/device/HaloKernel.h>

#include <vectorization.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] Float valueAt(const SignalPlane& plane, const ASizeT column, const ASizeT row) noexcept
        {
            return plane.row(row)[column / Float8::SIZE][column % Float8::SIZE];
        }
    }

    TEST_CLASS(HaloKernelTest)
    {
    public:
        // How many of a point's electrons land within a distance: the integral of arccos
        TEST_METHOD(theElectronsLandByTheirAnglesAndEnergies)
        {
            constexpr auto Radius = 40;
            const auto halo = HaloKernel(static_cast<Float>(Radius));
            for (const auto share : {0.25, 0.5, 0.75, 1.0})
            {
                auto within = 0.0;
                for (auto row = -Radius; row <= Radius; ++row)
                {
                    for (auto column = -Radius; column <= Radius; ++column)
                    {
                        if (std::hypot(row, column) <= share * Radius)
                        {
                            within += halo.weight(
                                static_cast<ASizeT>(std::abs(column)), static_cast<ASizeT>(std::abs(row))
                            );
                        }
                    }
                }
                const auto expected = share * std::acos(share) - std::sqrt(1 - share * share) + 1;
                Assert::AreEqual(expected, within, 0.01, L"within", LINE_INFO());
            }
            Assert::AreEqual(
                Zero<Float>(), halo.weight(static_cast<ASizeT>(30), static_cast<ASizeT>(30)), L"beyond", LINE_INFO()
            );
        }

        TEST_METHOD(aLightHasAHaloAroundIt)
        {
            constexpr ASizeT Size = 45;
            constexpr ASizeT Middle = 22;
            constexpr auto Share = static_cast<Float>(0.2);
            constexpr auto Light = static_cast<Float>(1000);
            const auto halo = HaloKernel(static_cast<Float>(12));
            SignalPlane plane(Size, Size);
            plane.row(Middle)[Middle / Float8::SIZE][Middle % Float8::SIZE] = Light;
            const auto scattered = halo.scatter(plane, Share);
            auto sum = Zero<Float>();
            for (auto row = Zero<ASizeT>(); row < Size; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < Size; ++column)
                {
                    const auto away = [](const ASizeT place)
                    {
                        return place > Middle ? place - Middle : Middle - place;
                    };
                    const auto isLight = row == Middle && column == Middle;
                    const auto kept = isLight ? (One<Float>() - Share) * Light : Zero<Float>();
                    const auto expected = kept + Share * Light * halo.weight(away(column), away(row));
                    const auto value = valueAt(scattered, column, row);
                    Assert::AreEqual(expected, value, static_cast<Float>(1e-3), L"lands", LINE_INFO());
                    sum += value;
                }
            }
            Assert::AreEqual(Light, sum, static_cast<Float>(0.05), L"none gets lost", LINE_INFO());
        }

        TEST_METHOD(anEvenImageStaysEven)
        {
            SignalPlane plane(static_cast<ASizeT>(19), static_cast<ASizeT>(6));
            for (auto row = Zero<ASizeT>(); row < plane.getHeight(); ++row)
            {
                std::fill_n(plane.row(row), plane.getBlocks(), Two<Float8>());
            }
            const auto scattered = HaloKernel(static_cast<Float>(9.3)).scatter(plane, Half<Float>());
            for (auto row = Zero<ASizeT>(); row < plane.getHeight(); ++row)
            {
                for (auto column = Zero<ASizeT>(); column < plane.getWidth(); ++column)
                {
                    Assert::AreEqual(
                        Two<Float>(), valueAt(scattered, column, row), static_cast<Float>(1e-4), L"even", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(aHaloWithinAPixelStaysInIt)
        {
            const auto halo = HaloKernel(static_cast<Float>(0.4));
            Assert::AreEqual(Zero<ASizeT>(), halo.getReach(), L"reach", LINE_INFO());
            Assert::AreEqual(One<Float>(), halo.weight(Zero<ASizeT>(), Zero<ASizeT>()), L"all", LINE_INFO());
        }
    };
}
