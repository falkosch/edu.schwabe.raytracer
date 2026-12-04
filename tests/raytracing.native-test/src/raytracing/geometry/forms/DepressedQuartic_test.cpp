#include "raytracing_tests.h"

#include <raytracing/geometry/forms/DepressedQuartic.h>

#include <cmath>
#include <limits>

namespace raytracer::test {
  TEST_CLASS(DepressedQuarticTest) {
    static Float4 valueAt(const DepressedQuartic &quartic, const Float4 &t) {
      return ((t * t + quartic.p) * t + quartic.q) * t + quartic.c;
    }

    static DepressedQuartic::Crossings crossingsOf(const DepressedQuartic &quartic) {
      const auto extrema = quartic.extrema();
      return quartic.crossings(extrema, valueAt(quartic, extrema.distances), Float4(static_cast<Float>(10)));
    }

    static void assertLanes(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
      for (auto lane = Zero<ASizeT>(); lane < Float4::SIZE; ++lane) {
        Assert::AreEqual(expected[lane], actual[lane], static_cast<Float>(1e-4), message, LINE_INFO());
      }
    }

  public:
    // (t^2 - 1) (t^2 - 4)
    TEST_METHOD(findsTheFourCrossingsOfTwoSpans) {
      const DepressedQuartic quartic{Float4(static_cast<Float>(-5)), Zero<Float4>(), Float4(static_cast<Float>(4))};
      const auto extrema = quartic.extrema();
      const auto lowest = std::sqrt(static_cast<Float>(2.5));
      Assert::IsFalse(extrema.single, L"three extrema", LINE_INFO());
      assertLanes(
          Float4(-lowest, Zero<Float>(), lowest, Zero<Float>()), zeroW(extrema.distances), L"lowest, highest and lowest"
      );
      const auto crossings = crossingsOf(quartic);
      Assert::IsFalse(crossings.empty(), L"it crosses", LINE_INFO());
      assertLanes(
          Float4(NegativeTwo<Float>(), NegativeOne<Float>(), One<Float>(), Two<Float>()),
          crossings.refined(Zero<Float4>(), One<Float4>()), L"crossings"
      );
    }

    // t^4 - 16
    TEST_METHOD(findsTheTwoCrossingsOfOneSpan) {
      const DepressedQuartic quartic{Zero<Float4>(), Zero<Float4>(), Float4(static_cast<Float>(-16))};
      Assert::IsTrue(quartic.extrema().single, L"one extremum", LINE_INFO());
      const auto crossings = crossingsOf(quartic).refined(Zero<Float4>(), One<Float4>());
      Assert::AreEqual(NegativeTwo<Float>(), x(crossings), static_cast<Float>(1e-3), L"into the span", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), y(crossings), L"no inner crossing", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), z(crossings), L"nor another", LINE_INFO());
      Assert::AreEqual(Two<Float>(), w(crossings), static_cast<Float>(1e-3), L"out of it", LINE_INFO());
    }

    // the second lowest point is above 0
    TEST_METHOD(missesTheSpanThatIsNone) {
      const DepressedQuartic quartic{
          Float4(static_cast<Float>(-5)), Float4(static_cast<Float>(3)), Float4(static_cast<Float>(7))
      };
      Assert::IsFalse(quartic.extrema().single, L"three extrema", LINE_INFO());
      const auto crossings = crossingsOf(quartic).refined(Zero<Float4>(), One<Float4>());
      Assert::IsTrue(x(crossings) < y(crossings), L"into and out of the first span", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), x(valueAt(quartic, xxxx(crossings))), static_cast<Float>(1e-2), L"entry", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), x(valueAt(quartic, yyyy(crossings))), static_cast<Float>(1e-2), L"exit", LINE_INFO()
      );
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), z(crossings), L"no second entry", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), w(crossings), L"nor exit", LINE_INFO());
    }

    TEST_METHOD(isEmptyAboveZero) {
      const DepressedQuartic twoLowestPoints{
          Float4(static_cast<Float>(-5)), Zero<Float4>(), Float4(static_cast<Float>(7))
      };
      Assert::IsTrue(crossingsOf(twoLowestPoints).empty(), L"two lowest points", LINE_INFO());
      const DepressedQuartic oneLowestPoint{One<Float4>(), One<Float4>(), One<Float4>()};
      Assert::IsTrue(crossingsOf(oneLowestPoint).empty(), L"one", LINE_INFO());
    }

    // by a value and a slope that aren't the quartic's
    TEST_METHOD(refinesByTheValueAndTheSlopeThere) {
      const DepressedQuartic quartic{Zero<Float4>(), Zero<Float4>(), Float4(static_cast<Float>(-16))};
      const auto crossings = crossingsOf(quartic).refined(
          Half<Float4>(), Float4(static_cast<Float>(-5), One<Float>(), One<Float>(), static_cast<Float>(5))
      );
      Assert::AreEqual(static_cast<Float>(-1.9), x(crossings), static_cast<Float>(1e-3), L"entry", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(1.9), w(crossings), static_cast<Float>(1e-3), L"exit", LINE_INFO());
    }
  };
}
