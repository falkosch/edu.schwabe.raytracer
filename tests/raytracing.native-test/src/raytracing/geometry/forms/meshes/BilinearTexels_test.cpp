#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/BilinearTexels.h>

#include <limits>

namespace raytracer::test
{
    namespace
    {
        // The texels around (u, v) of an image of the width and the height
        BilinearTexels texelsAt(const double u, const double v, const int width, const int height)
        {
            using Lane = Int4::ValueType;
            const Int4 resolution(
                static_cast<Lane>(width), static_cast<Lane>(height), static_cast<Lane>(width),
                static_cast<Lane>(height)
            );
            return BilinearTexels(
                Float4(static_cast<Float>(u), static_cast<Float>(v), Zero<Float>(), Zero<Float>()),
                convert<Float4>(resolution), resolution
            );
        }

        void assertIndices(
            const BilinearTexels& texels, const int i0, const int i1, const int i2, const int i3,
            const wchar_t* const what
        )
        {
            Assert::AreEqual(i0, static_cast<int>(x(texels.indices)), what, LINE_INFO());
            Assert::AreEqual(i1, static_cast<int>(y(texels.indices)), what, LINE_INFO());
            Assert::AreEqual(i2, static_cast<int>(z(texels.indices)), what, LINE_INFO());
            Assert::AreEqual(i3, static_cast<int>(w(texels.indices)), what, LINE_INFO());
        }

        void assertWeights(
            const BilinearTexels& texels, const double w0, const double w1, const double w2, const double w3,
            const wchar_t* const what
        )
        {
            const auto tolerance = static_cast<Float>(1e-5);
            Assert::AreEqual(static_cast<Float>(w0), x(texels.weights), tolerance, what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(w1), y(texels.weights), tolerance, what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(w2), z(texels.weights), tolerance, what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(w3), w(texels.weights), tolerance, what, LINE_INFO());
        }
    }

    // An image of 4 x 2 texels: the texel (column, row) has the index row * 4 + column, row 0 the bottom one
    TEST_CLASS(BilinearTexelsTest)
    {
    public:
        TEST_METHOD(aTexelsCenterTakesThatTexelAlone)
        {
            // the center of (1, 0): u = 1.5 / 4, v = 0.5 / 2
            const auto texels = texelsAt(0.375, 0.25, 4, 2);
            assertIndices(texels, 1, 2, 5, 6, L"(1, 0), its right neighbour and the two above them");
            assertWeights(texels, 1, 0, 0, 0, L"the texel alone");

            // the center of (2, 1)
            const auto upper = texelsAt(0.625, 0.75, 4, 2);
            Assert::AreEqual(6, static_cast<int>(x(upper.indices)), L"(2, 1)", LINE_INFO());
            assertWeights(upper, 1, 0, 0, 0, L"the texel alone");
        }

        TEST_METHOD(betweenTexelsTheWeightsAreTheSharesOfTheAreas)
        {
            // in the middle of the four texels (1, 0), (2, 0), (1, 1) and (2, 1)
            const auto middle = texelsAt(0.5, 0.5, 4, 2);
            assertIndices(middle, 1, 2, 5, 6, L"the four around the middle");
            assertWeights(middle, 0.25, 0.25, 0.25, 0.25, L"a quarter each");

            // a quarter of the way to the right, three quarters of the way up
            const auto off = texelsAt(0.4375, 0.625, 4, 2);
            assertIndices(off, 1, 2, 5, 6, L"the same four");
            assertWeights(off, 0.1875, 0.0625, 0.5625, 0.1875, L"(1 - fx)(1 - fy), fx(1 - fy), (1 - fx)fy, fx fy");

            // between two texels of one row
            const auto inRow = texelsAt(0.5, 0.25, 4, 2);
            assertIndices(inRow, 1, 2, 5, 6, L"the same four");
            assertWeights(inRow, 0.5, 0.5, 0, 0, L"half of each in the row");
        }

        TEST_METHOD(theImageRepeatsAcrossItsEdges)
        {
            // the corner: half a texel before the first column and row, which is the last ones
            const auto corner = texelsAt(0, 0, 4, 2);
            assertIndices(corner, 7, 4, 3, 0, L"the last column and row, then the first");
            assertWeights(corner, 0.25, 0.25, 0.25, 0.25, L"a quarter each");

            const auto opposite = texelsAt(1, 1, 4, 2);
            assertIndices(opposite, 7, 4, 3, 0, L"the same at (1, 1)");
            assertWeights(opposite, 0.25, 0.25, 0.25, 0.25, L"a quarter each");

            // the last texel's center: its successors are the first column and row
            const auto last = texelsAt(0.875, 0.75, 4, 2);
            assertIndices(last, 7, 4, 3, 0, L"(3, 1), then around the edges");
            assertWeights(last, 1, 0, 0, 0, L"the texel alone");

            // a period further, and one back
            const auto beyond = texelsAt(1.375, 2.25, 4, 2);
            assertIndices(beyond, 1, 2, 5, 6, L"as at (0.375, 0.25)");
            assertWeights(beyond, 1, 0, 0, 0, L"the texel alone");
            const auto before = texelsAt(-0.5, -0.5, 4, 2);
            assertIndices(before, 1, 2, 5, 6, L"as at (0.5, 0.5)");
            assertWeights(before, 0.25, 0.25, 0.25, 0.25, L"a quarter each");
        }

        TEST_METHOD(theWeightsSumToOneAndTheIndicesStayInTheImage)
        {
            for (auto step = -40; step <= 80; ++step)
            {
                const auto texels = texelsAt(0.0371 * step, -0.0913 * step + 0.21, 5, 3);
                Assert::AreEqual(
                    One<Float>(), horizontalSum(texels.weights), static_cast<Float>(1e-5), L"sum to 1", LINE_INFO()
                );
                Assert::IsTrue(allTrue(texels.weights >= Zero<Float4>()), L"none below 0", LINE_INFO());
                Assert::IsTrue(
                    allTrue((texels.indices >= Zero<Int4>()) & (texels.indices < Int4(15))), L"within the image",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(coordinatesThatAreNoNumbersStayInTheImage)
        {
            using Lane = Int4::ValueType;
            const Int4 resolution(Lane{4}, Lane{2}, Lane{4}, Lane{2});
            for (const auto value : {std::numeric_limits<Float>::quiet_NaN(), std::numeric_limits<Float>::infinity(),
                                     -std::numeric_limits<Float>::infinity()})
            {
                const BilinearTexels texels(Float4(value), convert<Float4>(resolution), resolution);
                Assert::IsTrue(
                    allTrue((texels.indices >= Zero<Int4>()) & (texels.indices < Int4(8))), L"within the image",
                    LINE_INFO()
                );
            }
        }
    };
}
