#include "raytracing_tests.h"

#include "raytracing/geometry/forms/tree/crown_length.h"

#include <array>
#include <utility>

namespace raytracer::test
{
    TEST_CLASS(CrownLengthTest)
    {
        TEST_METHOD(givesEachShapeItsOutline)
        {
            // at the top, 0.3 and 0.7 from it, in the middle, at the bottom
            const auto places = Float8(
                Zero<Float>(), static_cast<Float>(0.35), Half<Float>(), static_cast<Float>(0.7), One<Float>(),
                Zero<Float>(), Zero<Float>(), Zero<Float>()
            );
            const std::array<std::pair<CrownShape, std::array<double, 5>>, 8> shapes{{
                {CrownShape::Cone, {0.2, 0.48, 0.6, 0.76, 1.0}},
                {CrownShape::Sphere, {0.2, 0.91281, 1.0, 0.84721, 0.2}},
                {CrownShape::Hemisphere, {0.2, 0.618, 0.76569, 0.91281, 1.0}},
                {CrownShape::Cylinder, {1.0, 1.0, 1.0, 1.0, 1.0}},
                {CrownShape::TaperedCylinder, {0.5, 0.675, 0.75, 0.85, 1.0}},
                {CrownShape::Flame, {0.0, 0.5, 0.71429, 1.0, 0.0}},
                {CrownShape::InverseCone, {1.0, 0.72, 0.6, 0.44, 0.2}},
                {CrownShape::BluntFlame, {0.5, 0.75, 0.85714, 1.0, 0.5}},
            }};
            for (const auto& [shape, expected] : shapes)
            {
                const auto lengths = crownLength(shape, places);
                for (auto place = Zero<ASizeT>(); place < expected.size(); ++place)
                {
                    Assert::AreEqual(
                        static_cast<Float>(expected[place]), lengths[place], static_cast<Float>(2e-5), L"a length",
                        LINE_INFO()
                    );
                }
            }
        }
    };
}
