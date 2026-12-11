#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>

#include <vector>

namespace scenemodel::test
{
    TEST_CLASS (SpectrumTableTest)
    {
        public
        :
        // Linear between the values, held beyond them; one value everywhere; none 0
        TEST_METHOD(valuesAreLinearBetweenAndHeldBeyond)
        {
            const auto values = raytracer::floatArray({0.2, 0.6, 1.0, 0.4});
            const SpectrumTable table{
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            };
            const auto wavelengths = Float8(
                static_cast<Float>(380), static_cast<Float>(400), static_cast<Float>(450), static_cast<Float>(500),
                static_cast<Float>(600), static_cast<Float>(650), static_cast<Float>(700), static_cast<Float>(800)
            );
            const auto expected = raytracer::floatArray({0.2, 0.2, 0.4, 0.6, 1.0, 0.7, 0.4, 0.4});
            const auto at = table.at(wavelengths);
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(expected[lane], at[lane], static_cast<Float>(1e-6), L"the table", LINE_INFO());
            }

            const SpectrumTable single{{}, static_cast<Float>(500), Zero<Float>(), {static_cast<Float>(0.7)}};
            Assert::AreEqual(static_cast<Float>(0.7), single.at(wavelengths)[7], L"one value", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), SpectrumTable{}.at(wavelengths)[0], L"none", LINE_INFO());
        }

        TEST_METHOD(equalByAllMembers)
        {
            const SpectrumTable table{
                "a", static_cast<Float>(400), static_cast<Float>(10), {One<Float>(), Zero<Float>()}
            };
            auto other = table;
            Assert::IsTrue(other == table, L"a copy", LINE_INFO());
            other.file = "b";
            Assert::IsFalse(other == table, L"the file", LINE_INFO());
            other = table;
            other.values[1] = Half<Float>();
            Assert::IsFalse(other == table, L"a value", LINE_INFO());
            other = table;
            other.step = static_cast<Float>(5);
            Assert::IsFalse(other == table, L"the step", LINE_INFO());
            other = table;
            other.first = static_cast<Float>(390);
            Assert::IsFalse(other == table, L"the first", LINE_INFO());
            other = table;
            other.shape = SpectrumShape{};
            Assert::IsFalse(other == table, L"the shape", LINE_INFO());
        }

        // A shape's values every nm from 380 to 780 nm, the shape kept
        TEST_METHOD(aShapeIsTabulatedEveryNanometre)
        {
            SpectrumShape shape;
            shape.bands.push_back({static_cast<Float>(532.5), static_cast<Float>(20), One<Float>()});
            shape.edges.push_back({static_cast<Float>(600), static_cast<Float>(30)});
            const auto table = SpectrumTable::ofShape(shape);
            Assert::IsTrue(table.file.empty(), L"in the scene", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(380), table.first, L"from 380 nm", LINE_INFO());
            Assert::AreEqual(One<Float>(), table.step, L"every nm", LINE_INFO());
            Assert::AreEqual(ASizeT{401}, table.values.size(), L"to 780 nm", LINE_INFO());
            Assert::IsTrue(table.shape == shape, L"the shape kept", LINE_INFO());
            for (const auto index : {ASizeT{0}, ASizeT{152}, ASizeT{220}, ASizeT{400}})
            {
                const auto wavelength = static_cast<Float>(380 + index);
                Assert::AreEqual(shape.at(Float8(wavelength))[0], table.values[index], L"its values", LINE_INFO());
            }
            // linear between them
            const auto between = table.at(Float8(static_cast<Float>(532.5)))[0];
            Assert::AreEqual(Half<Float>() * (table.values[152] + table.values[153]), between, static_cast<Float>(1e-6),
                             L"between the nm", LINE_INFO());
        }
    };
}
