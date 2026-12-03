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
      return quartic.crossings(extrema, valueAt(quartic, extrema.distances), Float4(10.0f));
    }

    static void assertLanes(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
      for (auto lane = Zero<ASizeT>(); lane < Float4::SIZE; ++lane) {
        Assert::AreEqual(expected[lane], actual[lane], 1e-4f, message, LINE_INFO());
      }
    }

  public:
    // (t^2 - 1) (t^2 - 4)
    TEST_METHOD(findsTheFourCrossingsOfTwoSpans) {
      const DepressedQuartic quartic{Float4(-5.0f), Zero<Float4>(), Float4(4.0f)};
      const auto extrema = quartic.extrema();
      const auto lowest = std::sqrt(2.5f);
      Assert::IsFalse(extrema.single, L"three extrema", LINE_INFO());
      assertLanes(Float4(-lowest, 0.0f, lowest, 0.0f), zeroW(extrema.distances), L"lowest, highest and lowest");
      const auto crossings = crossingsOf(quartic);
      Assert::IsFalse(crossings.empty(), L"it crosses", LINE_INFO());
      assertLanes(Float4(-2.0f, -1.0f, 1.0f, 2.0f), crossings.refined(Zero<Float4>(), One<Float4>()), L"crossings");
    }

    // t^4 - 16
    TEST_METHOD(findsTheTwoCrossingsOfOneSpan) {
      const DepressedQuartic quartic{Zero<Float4>(), Zero<Float4>(), Float4(-16.0f)};
      Assert::IsTrue(quartic.extrema().single, L"one extremum", LINE_INFO());
      const auto crossings = crossingsOf(quartic).refined(Zero<Float4>(), One<Float4>());
      Assert::AreEqual(-2.0f, x(crossings), 1e-3f, L"into the span", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), y(crossings), L"no inner crossing", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), z(crossings), L"nor another", LINE_INFO());
      Assert::AreEqual(2.0f, w(crossings), 1e-3f, L"out of it", LINE_INFO());
    }

    // the second lowest point is above 0
    TEST_METHOD(missesTheSpanThatIsNone) {
      const DepressedQuartic quartic{Float4(-5.0f), Float4(3.0f), Float4(7.0f)};
      Assert::IsFalse(quartic.extrema().single, L"three extrema", LINE_INFO());
      const auto crossings = crossingsOf(quartic).refined(Zero<Float4>(), One<Float4>());
      Assert::IsTrue(x(crossings) < y(crossings), L"into and out of the first span", LINE_INFO());
      Assert::AreEqual(0.0f, x(valueAt(quartic, xxxx(crossings))), 1e-2f, L"entry", LINE_INFO());
      Assert::AreEqual(0.0f, x(valueAt(quartic, yyyy(crossings))), 1e-2f, L"exit", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), z(crossings), L"no second entry", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::infinity(), w(crossings), L"nor exit", LINE_INFO());
    }

    TEST_METHOD(isEmptyAboveZero) {
      const DepressedQuartic twoLowestPoints{Float4(-5.0f), Zero<Float4>(), Float4(7.0f)};
      Assert::IsTrue(crossingsOf(twoLowestPoints).empty(), L"two lowest points", LINE_INFO());
      const DepressedQuartic oneLowestPoint{One<Float4>(), One<Float4>(), One<Float4>()};
      Assert::IsTrue(crossingsOf(oneLowestPoint).empty(), L"one", LINE_INFO());
    }

    // by a value and a slope that aren't the quartic's
    TEST_METHOD(refinesByTheValueAndTheSlopeThere) {
      const DepressedQuartic quartic{Zero<Float4>(), Zero<Float4>(), Float4(-16.0f)};
      const auto crossings = crossingsOf(quartic).refined(Half<Float4>(), Float4(-5.0f, 1.0f, 1.0f, 5.0f));
      Assert::AreEqual(-1.9f, x(crossings), 1e-3f, L"entry", LINE_INFO());
      Assert::AreEqual(1.9f, w(crossings), 1e-3f, L"exit", LINE_INFO());
    }
  };
}
