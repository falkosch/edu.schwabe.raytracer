#include "raytracing_tests.h"

#include <raytracing/common/SeededRandom.h>

#include <array>

namespace raytracer::test
{
    TEST_CLASS (SeededRandomTest)
    {
        public
        :
        // A seed's numbers are the same with every compiler and in both precisions: 24 bits of an integer hash
        TEST_METHOD(aSeedGivesItsNumbers)
        {
            SeededRandom random{6};
            for (const auto expected : {16556915, 8685428, 7654348, 7816352})
            {
                Assert::AreEqual(
                    static_cast<Float>(expected) / static_cast<Float>(1 << 24), random.next(), L"the next", LINE_INFO()
                );
            }
        }

        TEST_METHOD(numbersLieWithinTheirBounds)
        {
            SeededRandom random{17};
            constexpr auto Count = 20000;
            auto sum = Zero<Float_64>();
            std::array<int, 5> whole{};
            auto happened = 0;
            for (auto index = 0; index < Count; ++index)
            {
                const auto value = random.between(-2.0, 3.0);
                Assert::IsTrue(value >= NegativeTwo<Float>() && value < static_cast<Float>(3), L"real", LINE_INFO());
                sum += static_cast<Float_64>(value);
                const auto number = random.between(3, 7);
                Assert::IsTrue(number >= 3 && number <= 7, L"whole", LINE_INFO());
                ++whole[static_cast<ASizeT>(number - 3)];
                happened += random.chance(0.3) ? 1 : 0;
            }
            Assert::AreEqual(0.5, sum / Count, 0.05, L"the mean", LINE_INFO());
            for (const auto count : whole)
            {
                Assert::AreEqual(0.2, static_cast<Float_64>(count) / Count, 0.02, L"each whole number", LINE_INFO());
            }
            Assert::AreEqual(0.3, static_cast<Float_64>(happened) / Count, 0.02, L"the events", LINE_INFO());
        }

        // A part's numbers don't depend on how many the whole or the other parts have taken
        TEST_METHOD(partsHaveNumbersOfTheirOwn)
        {
            SeededRandom random{5};
            auto first = random.part(0);
            auto second = random.part(1);
            const auto expected = first.next();
            Assert::AreNotEqual(expected, second.next(), L"another part", LINE_INFO());
            Assert::AreNotEqual(expected, SeededRandom{5}.next(), L"the whole", LINE_INFO());
            static_cast<void>(random.next()); // the count of the whole moves on
            Assert::AreEqual(expected, random.part(0).next(), L"the part again", LINE_INFO());
        }
    };
}
