#include "../../../stdafx.h"

#include "fog_test_scenes.h"

#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/shading/fog/FormDepth.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <random>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace raytracer::test
{
    TEST_CLASS(FormDepthTest)
    {
    public:
        // The depth of a form's points against its distance function (negative inside), per that of its deepest point
        static void assertDepths(
            const std::shared_ptr<const Form>& form, const std::function<double(double, double, double)>& distance,
            const double deepest, const double tolerance, const wchar_t* const name
        )
        {
            const FormDepth depth(form);
            std::mt19937 generator(3);
            std::uniform_real_distribution<double> even(-1.0, 1.0);
            for (auto count = 0; count < 500; ++count)
            {
                Float3x8 points;
                std::array<double, 8> expected{};
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    const auto px = even(generator);
                    const auto py = even(generator);
                    const auto pz = even(generator);
                    points.soaX[lane] = static_cast<Float>(px);
                    points.soaY[lane] = static_cast<Float>(py);
                    points.soaZ[lane] = static_cast<Float>(pz);
                    expected[lane] = -distance(px, py, pz) / deepest;
                }
                const auto depths = depth.at(points);
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    if (expected[lane] > 0)
                    {
                        Assert::AreEqual(
                            expected[lane], static_cast<double>(depths[lane]), tolerance, name, LINE_INFO()
                        );
                    }
                    else if (expected[lane] < -tolerance)
                    {
                        Assert::IsTrue(depths[lane] < Zero<Float>(), name, LINE_INFO());
                    }
                }
            }
        }

        TEST_METHOD(depthsAreTheDistancesToTheSurface)
        {
            assertDepths(std::make_shared<const Sphere>(), [](const double x, const double y, const double z)
            {
                return std::sqrt(x * x + y * y + z * z) - 1;
            }, 1, 0.03, L"sphere");
            assertDepths(std::make_shared<const Box>(), [](const double x, const double y, const double z)
            {
                return std::max({std::abs(x), std::abs(y), std::abs(z)}) - 1;
            }, 1, 0.03, L"box");
            // the outer radius 1, the tube's 0.3
            assertDepths(
                std::make_shared<const Torus>(static_cast<Float>(0.3)),
                [](const double x, const double y, const double z)
                {
                    return std::hypot(std::hypot(x, z) - 0.7, y) - 0.3;
                }, 0.3, 0.1, L"torus"
            );
            // the deepest: in the corners, as far from their three faces as from the ball
            const auto corner = (std::sqrt(3.0) - HollowRadius) / (std::sqrt(3.0) + 1);
            assertDepths(hollowBox(), [](const double x, const double y, const double z)
            {
                return std::max(
                    std::max({std::abs(x), std::abs(y), std::abs(z)}) - 1,
                    HollowRadius - std::sqrt(x * x + y * y + z * z)
                );
            }, corner, 0.1, L"hollow box");
        }
    };
}
