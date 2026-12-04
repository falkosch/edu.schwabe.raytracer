#include "vectorization_tests.h"

#include <cstdlib>

namespace vectorization::test {
  TEST_CLASS(v_i16_16_FunctionsTest) {
  public:
    // distinct values, negative in the odd lanes
    static v_i16_16 givenLanes() {
      return lanesOf<v_i16_16>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<Int_16>(i % 2 == 0 ? value : -value);
    }

    // The sample vectors, and ones with an extreme value in a single lane
    template <typename Body>
    static void forEachVector(const Body &body) {
      forEachSample<v_i16_16>(body);
      for (const auto extreme : {std::numeric_limits<Int_16>::min(), std::numeric_limits<Int_16>::max()}) {
        for (auto lane = Zero<ASizeT>(); lane < v_i16_16::SIZE; ++lane) {
          body(lanesOf<v_i16_16>([&](const ASizeT i) {
            return i == lane ? static_cast<Int_64>(extreme) : givenLane(i);
          }));
        }
      }
    }

    // Folds the lanes from the first to the last
    template <typename Fold>
    static Int_16 folded(const Int_64 start, const Fold &fold) {
      auto result = start;
      for (auto i = Zero<ASizeT>(); i < v_i16_16::SIZE; ++i) {
        result = fold(result, i);
      }
      return static_cast<Int_16>(result);
    }

    static void
    assertHorizontal(const Int_16 expected, const Int_16 scalar, const v_i16_16 &vector, const wchar_t *message) {
      Assert::AreEqual(static_cast<Int_64>(expected), static_cast<Int_64>(scalar), message, LINE_INFO());
      assertLanes(
          [&](ASizeT) {
            return expected;
          },
          vector, message, LINE_INFO()
      );
    }

    TEST_METHOD(andnotClearsTheBitsOfTheFirst) {
      assertForSamplePairs<v_i16_16>(
          [](const Int_64 a, const Int_64 b) {
            return ~a & b;
          },
          [](const v_i16_16 &a, const v_i16_16 &b) {
            return andnot(a, b);
          },
          L"andnot(a, b)", LINE_INFO()
      );
    }

    TEST_METHOD(isNegativeSetsTheBitsOfNegativeLanes) {
      forEachSample<v_i16_16>([](const v_i16_16 &v) {
        auto expected = Zero<UInt_32>();
        for (auto i = Zero<ASizeT>(); i < v_i16_16::SIZE; ++i) {
          expected |= static_cast<UInt_32>(v[i] < 0) << i;
        }
        Assert::AreEqual(static_cast<Int_32>(expected), isNegative(v), L"isNegative", LINE_INFO());
      });
    }

    TEST_METHOD(absWrapsTheLowestValue) {
      forEachSample<v_i16_16>([](const v_i16_16 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return std::abs(static_cast<Int_64>(v[i]));
            },
            abs(v), L"abs(v)", LINE_INFO()
        );
      });
    }

    TEST_METHOD(squares) {
      forEachSample<v_i16_16>([](const v_i16_16 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Int_64>(v[i]) * v[i];
            },
            sqr(v), L"sqr(v)", LINE_INFO()
        );
      });
    }

    TEST_METHOD(minAndMaxPerLane) {
      assertForSamplePairs<v_i16_16>(
          [](const Int_64 a, const Int_64 b) {
            return std::min(a, b);
          },
          [](const v_i16_16 &a, const v_i16_16 &b) {
            return min(a, b);
          },
          L"min(a, b)", LINE_INFO()
      );
      assertForSamplePairs<v_i16_16>(
          [](const Int_64 a, const Int_64 b) {
            return std::max(a, b);
          },
          [](const v_i16_16 &a, const v_i16_16 &b) {
            return max(a, b);
          },
          L"max(a, b)", LINE_INFO()
      );
    }

    TEST_METHOD(minAndMaxOverTheLanes) {
      forEachVector([](const v_i16_16 &v) {
        const auto lowest = folded(v[0], [&](const Int_64 r, const ASizeT i) {
          return std::min<Int_64>(r, v[i]);
        });
        const auto highest = folded(v[0], [&](const Int_64 r, const ASizeT i) {
          return std::max<Int_64>(r, v[i]);
        });
        assertHorizontal(lowest, min(v), minv(v), L"min");
        assertHorizontal(highest, max(v), maxv(v), L"max");
      });
    }

    TEST_METHOD(sumsAndLengthsWrapAround) {
      forEachVector([](const v_i16_16 &v) {
        const auto sum = folded(0, [&](const Int_64 r, const ASizeT i) {
          return r + v[i];
        });
        const auto manhattanLength = folded(0, [&](const Int_64 r, const ASizeT i) {
          return r + std::abs(static_cast<Int_64>(v[i]));
        });
        assertHorizontal(sum, horizontalSum(v), horizontalSumv(v), L"horizontalSum");
        assertHorizontal(manhattanLength, length(v), lengthv(v), L"length");
      });
    }

    TEST_METHOD(dotProductsAndDistancesWrapAround) {
      forEachSamplePair<v_i16_16>([](const v_i16_16 &a, const v_i16_16 &b) {
        const auto product = folded(0, [&](const Int_64 r, const ASizeT i) {
          return r + static_cast<Int_64>(a[i]) * b[i];
        });
        const auto manhattanDistance = folded(0, [&](const Int_64 r, const ASizeT i) {
          return r + std::abs(static_cast<Int_64>(a[i]) - b[i]);
        });
        assertHorizontal(product, dot(a, b), dotv(a, b), L"dot");
        assertHorizontal(manhattanDistance, distance(a, b), distancev(a, b), L"distance");
      });
    }

    TEST_METHOD(multipliesAndAdds) {
      forEachSamplePair<v_i16_16>([](const v_i16_16 &a, const v_i16_16 &b) {
        const auto c = lanesOf<v_i16_16>([&](const ASizeT i) {
          return b[(i + 1) % v_i16_16::SIZE] ^ a[i];
        });
        const auto product = [&](const ASizeT i) {
          return static_cast<Int_64>(a[i]) * b[i];
        };
        assertLanes(
            [&](const ASizeT i) {
              return product(i) + c[i];
            },
            multiplyAdd(a, b, c), L"multiplyAdd(a, b, c)", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return product(i) - c[i];
            },
            multiplySub(a, b, c), L"multiplySub(a, b, c)", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? product(i) - c[i] : product(i) + c[i];
            },
            multiplyAddSub(a, b, c), L"multiplyAddSub(a, b, c)", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? product(i) + c[i] : product(i) - c[i];
            },
            multiplySubAdd(a, b, c), L"multiplySubAdd(a, b, c)", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return c[i] - product(i);
            },
            negativeMultiplyAdd(a, b, c), L"negativeMultiplyAdd(a, b, c)", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return -product(i) - c[i];
            },
            negativeMultiplySub(a, b, c), L"negativeMultiplySub(a, b, c)", LINE_INFO()
        );
      });
    }

    TEST_METHOD(addSubtractAlternates) {
      forEachSamplePair<v_i16_16>([](const v_i16_16 &a, const v_i16_16 &b) {
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? static_cast<Int_64>(a[i]) - b[i] : static_cast<Int_64>(a[i]) + b[i];
            },
            addSubtract(a, b), L"addSubtract", LINE_INFO()
        );
      });
    }

    TEST_METHOD(moduloIsTheRemainder) {
      assertForSamplePairs<v_i16_16>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? a : a % b;
          },
          [](const v_i16_16 &a, const v_i16_16 &b) {
            return modulo(a, b);
          },
          L"modulo(a, b)", LINE_INFO()
      );
    }

    TEST_METHOD(clampsPerLane) {
      forEachSamplePair<v_i16_16>([](const v_i16_16 &a, const v_i16_16 &b) {
        const auto c = lanesOf<v_i16_16>([&](const ASizeT i) {
          return b[(i + 1) % v_i16_16::SIZE] ^ a[i];
        });
        assertLanes(
            [&](const ASizeT i) {
              return std::clamp(a[i], std::min(b[i], c[i]), std::max(b[i], c[i]));
            },
            clamp(a, min(b, c), max(b, c)), L"clamp", LINE_INFO()
        );
      });
    }

    TEST_METHOD(argminAndArgmaxFindTheLastExtreme) {
      forEachVector([](const v_i16_16 &v) {
        auto smallest = Zero<ASizeT>();
        auto largest = Zero<ASizeT>();
        for (auto i = One<ASizeT>(); i < v_i16_16::SIZE; ++i) {
          smallest = v[i] <= v[smallest] ? i : smallest;
          largest = v[i] >= v[largest] ? i : largest;
        }
        Assert::AreEqual(smallest, argmin(v), L"argmin", LINE_INFO());
        Assert::AreEqual(largest, argmax(v), L"argmax", LINE_INFO());
      });
      Assert::AreEqual(ASizeT{15}, argmin(One<v_i16_16>()), L"argmin of equal lanes", LINE_INFO());
      Assert::AreEqual(ASizeT{15}, argmax(Zero<v_i16_16>()), L"argmax of equal lanes", LINE_INFO());
    }

    TEST_METHOD(testsAreBitwise) {
      const auto assertTests = [](const bool all, const bool any, const v_i16_16 &v, const wchar_t *message) {
        Assert::AreEqual(all, allTrue(v), message, LINE_INFO());
        Assert::AreEqual(!all, anyFalse(v), message, LINE_INFO());
        Assert::AreEqual(any, anyTrue(v), message, LINE_INFO());
        Assert::AreEqual(!any, allFalse(v), message, LINE_INFO());
      };
      assertTests(true, true, ~Zero<v_i16_16>(), L"all bits");
      assertTests(false, false, Zero<v_i16_16>(), L"no bit");
      for (auto lane = Zero<ASizeT>(); lane < v_i16_16::SIZE; ++lane) {
        const auto mask = lanesOf<v_i16_16>([&](const ASizeT i) {
          return laneMask(i == lane);
        });
        const auto bit = lanesOf<v_i16_16>([&](const ASizeT i) {
          return i == lane ? 1 : 0;
        });
        assertTests(false, true, mask, L"one lane");
        assertTests(false, true, ~mask, L"all lanes but one");
        assertTests(false, true, bit, L"one bit");
        assertTests(false, true, ~bit, L"all bits but one");
      }
    }
  };
}
