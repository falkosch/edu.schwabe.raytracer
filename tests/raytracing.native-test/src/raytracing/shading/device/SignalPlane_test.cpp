#include "raytracing_tests.h"

#include <raytracing/shading/device/SignalPlane.h>

#include <vectorization.h>

namespace raytracer::test
{
    TEST_CLASS(SignalPlaneTest)
    {
    public:
        TEST_METHOD(columnsBecomeRows)
        {
            // (neither side whole blocks)
            constexpr ASizeT Width = 13;
            constexpr ASizeT Height = 9;
            SignalPlane plane(Width, Height);
            for (auto row = Zero<ASizeT>(); row < Height; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < Width; ++column)
                {
                    plane.row(row)[column / Float8::SIZE][column % Float8::SIZE] =
                        static_cast<Float>(row * Width + column);
                }
            }
            const auto turned = plane.transposed();
            Assert::AreEqual(Height, turned.getWidth(), L"width", LINE_INFO());
            Assert::AreEqual(Width, turned.getHeight(), L"height", LINE_INFO());
            for (auto row = Zero<ASizeT>(); row < Height; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < Width; ++column)
                {
                    Assert::AreEqual(
                        static_cast<Float>(row * Width + column),
                        turned.row(column)[row / Float8::SIZE][row % Float8::SIZE], L"value", LINE_INFO()
                    );
                }
            }
        }
    };
}
