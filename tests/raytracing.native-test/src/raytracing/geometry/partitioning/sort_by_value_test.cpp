#include "raytracing_tests.h"

#include "raytracing/geometry/partitioning/treebalancer/sort_by_value.h"

#include <algorithm>
#include <random>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(SortByValueTest)
    {
        // Sorts the values' indices and compares with a stable sort of them by the values.
        static void assertSorts(const std::vector<Float>& values)
        {
            std::vector<IndexedValue> sorted;
            std::vector<ASizeT> expected;
            for (auto i = Zero<ASizeT>(); i < values.size(); ++i)
            {
                sorted.emplace_back(values[i], i);
                expected.push_back(i);
            }
            sortByValue(sorted);
            std::ranges::stable_sort(expected, [&](const ASizeT a, const ASizeT b) { return values[a] < values[b]; });

            Assert::AreEqual(expected.size(), sorted.size(), L"all of them", LINE_INFO());
            for (auto i = Zero<ASizeT>(); i < expected.size(); ++i)
            {
                Assert::AreEqual(
                    expected[i], static_cast<ASizeT>(sorted[i].index), L"ascending, equal values in order", LINE_INFO()
                );
            }
        }

        // values between -range and range, some of them equal, and zeros of both signs
        static std::vector<Float> valuesWithTies(const ASizeT count, const Float range)
        {
            std::mt19937 random{3};
            std::uniform_real_distribution<Float> value{-range, range};
            std::vector<Float> values;
            for (auto i = Zero<ASizeT>(); i < count; ++i)
            {
                switch (i % 5)
                {
                case 0: values.push_back(NegativeZero<Float>());
                    break;
                case 1: values.push_back(Zero<Float>());
                    break;
                case 2: values.push_back(values[values.size() / 2]);
                    break;
                default: values.push_back(value(random));
                }
            }
            return values;
        }

    public:
        TEST_METHOD(sortsFewValues)
        {
            assertSorts({});
            assertSorts({One<Float>()});
            assertSorts(
                {One<Float>(), NegativeOne<Float>(), Zero<Float>(), NegativeZero<Float>(), One<Float>(),
                 NegativeTwo<Float>(), static_cast<Float>(1e-30), static_cast<Float>(-1e-30), static_cast<Float>(1e30),
                 static_cast<Float>(-1e30)}
            );
            assertSorts(valuesWithTies(ASizeT{200}, static_cast<Float>(10)));
        }

        TEST_METHOD(sortsManyValues)
        {
            assertSorts(valuesWithTies(ASizeT{10000}, static_cast<Float>(1e-3)));
            assertSorts(valuesWithTies(ASizeT{10000}, static_cast<Float>(1e6)));
            // passes whose digit all values share
            assertSorts(std::vector<Float>(ASizeT{2000}, OneHalf<Float>()));
        }
    };
}
