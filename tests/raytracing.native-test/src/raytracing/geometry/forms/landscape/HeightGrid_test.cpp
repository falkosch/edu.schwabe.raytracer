#include "raytracing_tests.h"

#include "raytracing/geometry/forms/landscape/HeightGrid.h"

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS(HeightGridTest)
    {
        TEST_METHOD(coversItsSidesWithCellsAboutSquare)
        {
            const HeightGrid grid(Float2(static_cast<Float>(6), static_cast<Float>(3)), 100);
            Assert::AreEqual(static_cast<ASizeT>(101), grid.getColumns(), L"along x", LINE_INFO());
            Assert::AreEqual(static_cast<ASizeT>(51), grid.getRows(), L"along z", LINE_INFO());
            Assert::AreEqual(static_cast<ASizeT>(104), grid.getStride(), L"8 at a time", LINE_INFO());

            const auto last = (grid.getRows() - One<ASizeT>()) * grid.getStride() + grid.getColumns() - One<ASizeT>();
            Assert::AreEqual(static_cast<Float>(-3), grid.getXs()[0], L"left", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-1.5), grid.getZs()[0], L"back", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), grid.getXs()[last], L"right", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.5), grid.getZs()[last], L"front", LINE_INFO());

            const HeightGrid least(Float2(One<Float>(), static_cast<Float>(100)), 1);
            Assert::AreEqual(static_cast<ASizeT>(2), least.getColumns(), L"a cell at least", LINE_INFO());
            Assert::AreEqual(static_cast<ASizeT>(2), least.getRows(), L"a cell at least", LINE_INFO());
        }

        TEST_METHOD(pointsLieOffTheLinesButOnTheEdges)
        {
            const HeightGrid grid(Float2(static_cast<Float>(8), static_cast<Float>(8)), 64);
            const auto spacing = grid.getSpacing();
            const auto lastColumn = grid.getColumns() - One<ASizeT>();
            const auto lastRow = grid.getRows() - One<ASizeT>();
            auto shifted = Zero<ASizeT>();
            for (auto j = Zero<ASizeT>(); j <= lastRow; ++j)
            {
                for (auto i = Zero<ASizeT>(); i <= lastColumn; ++i)
                {
                    const auto at = j * grid.getStride() + i;
                    const auto alongX = (grid.getXs()[at] + static_cast<Float>(4)) / x(spacing) - static_cast<Float>(i);
                    const auto alongZ = (grid.getZs()[at] + static_cast<Float>(4)) / y(spacing) - static_cast<Float>(j);
                    constexpr auto most = HeightGrid::MaxShift + static_cast<Float>(1e-3);
                    Assert::IsTrue(std::abs(alongX) <= most && std::abs(alongZ) <= most, L"within its cell",
                                   LINE_INFO());
                    if (i == Zero<ASizeT>() || i == lastColumn)
                    {
                        Assert::AreEqual(Zero<Float>(), alongX, L"on the side", LINE_INFO());
                    }
                    if (j == Zero<ASizeT>() || j == lastRow)
                    {
                        Assert::AreEqual(Zero<Float>(), alongZ, L"on the front or the back", LINE_INFO());
                    }
                    shifted += std::abs(alongX) > static_cast<Float>(0.05) ? One<ASizeT>() : Zero<ASizeT>();
                }
            }
            Assert::IsTrue(shifted > static_cast<ASizeT>(3000), L"most points are off", LINE_INFO());
        }
    };
}
