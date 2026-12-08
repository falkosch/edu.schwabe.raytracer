#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_FunctionsTest) {
  public:
    static v_f64_8 givenA() {
      return v_f64_8(1.5, -2.25, 3.0, -4.75, 5.5, -6.125, 0.5, 8.0);
    }

    static v_f64_8 givenB() {
      return v_f64_8(-0.5, 4.0, 2.5, -1.25, 3.0, 7.0, -8.5, 0.75);
    }

    static v_f64_8 givenC() {
      return v_f64_8(10.0, -20.0, 30.0, 0.25, -50.0, 60.5, 70.0, -80.0);
    }

    TEST_METHOD(computesLaneByLane) {
      const auto a = givenA();
      const auto b = givenB();
      assertLanes(
          [&](const ASizeT i) {
            return std::min(a[i], b[i]);
          },
          min(a, b), L"min", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::max(a[i], b[i]);
          },
          max(a, b), L"max", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::abs(a[i]);
          },
          abs(a), L"abs", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] * a[i];
          },
          sqr(a), L"sqr", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::sqrt(std::abs(a[i]));
          },
          sqrt(abs(a)), L"sqrt", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::ceil(a[i]);
          },
          ceil(a), L"ceil", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::floor(a[i]);
          },
          floor(a), L"floor", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::nearbyint(a[i]);
          },
          round(a), L"round", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] - std::floor(a[i]);
          },
          fract(a), L"fract", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] - std::floor(a[i] / b[i]) * b[i];
          },
          modulo(a, b), L"modulo", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::max(-1.0, std::min(a[i], 4.0));
          },
          clamp(a, v_f64_8(-1.0), v_f64_8(4.0)), L"clamp", LINE_INFO()
      );
      const auto reciprocals = reciprocal(a);
      const auto roots = rsqrt(abs(a));
      for (auto i = Zero<ASizeT>(); i < v_f64_8::SIZE; ++i) {
        Assert::AreEqual(1.0 / a[i], reciprocals[i], 1e-15, L"reciprocal", LINE_INFO());
      }
      for (auto i = Zero<ASizeT>(); i < v_f64_8::SIZE; ++i) {
        Assert::AreEqual(1.0 / std::sqrt(std::abs(a[i])), roots[i], 1e-15, L"rsqrt", LINE_INFO());
      }
    }

    TEST_METHOD(mixes) {
      const auto a = givenA();
      const auto b = givenB();
      assertLanes(
          [&](const ASizeT i) {
            return a[i];
          },
          mix(a, b, 0.0), L"mix 0", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return b[i];
          },
          mix(a, b, 1.0), L"mix 1", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] + (b[i] - a[i]) * (i % 2 == 0 ? 0.5 : 0.25);
          },
          mix(a, b, v_f64_8(0.5, 0.25, 0.5, 0.25, 0.5, 0.25, 0.5, 0.25)), L"mix per lane", LINE_INFO()
      );
    }

    TEST_METHOD(multipliesAndAdds) {
      const auto a = givenA();
      const auto b = givenB();
      const auto c = givenC();
      // small enough for exact products
      assertLanes(
          [&](const ASizeT i) {
            return a[i] * b[i] + c[i];
          },
          multiplyAdd(a, b, c), L"multiplyAdd", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] * b[i] - c[i];
          },
          multiplySub(a, b, c), L"multiplySub", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i % 2 == 0 ? a[i] * b[i] - c[i] : a[i] * b[i] + c[i];
          },
          multiplyAddSub(a, b, c), L"multiplyAddSub", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i % 2 == 0 ? a[i] * b[i] + c[i] : a[i] * b[i] - c[i];
          },
          multiplySubAdd(a, b, c), L"multiplySubAdd", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return c[i] - a[i] * b[i];
          },
          negativeMultiplyAdd(a, b, c), L"negativeMultiplyAdd", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return -(a[i] * b[i]) - c[i];
          },
          negativeMultiplySub(a, b, c), L"negativeMultiplySub", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return i % 2 == 0 ? a[i] - b[i] : a[i] + b[i];
          },
          addSubtract(a, b), L"addSubtract", LINE_INFO()
      );
    }

    TEST_METHOD(reducesAllLanes) {
      const auto a = givenA();
      const auto b = givenB();
      const auto over = [](const auto &term) {
        auto sum = 0.0;
        for (auto i = Zero<ASizeT>(); i < v_f64_8::SIZE; ++i) {
          sum += term(i);
        }
        return sum;
      };
      const auto expect = [](const Float_64 expected, const Float_64 scalar, const v_f64_8 &vector,
                             const wchar_t *const message) {
        Assert::AreEqual(expected, scalar, 1e-14, message, LINE_INFO());
        assertLanes(
            [&](ASizeT) {
              return scalar;
            },
            vector, message, LINE_INFO()
        );
      };
      const auto lengthA = std::sqrt(over([&](const ASizeT i) {
        return a[i] * a[i];
      }));
      expect(-6.125, min(a), minv(a), L"min");
      expect(8.0, max(a), maxv(a), L"max");
      expect(
          over([&](const ASizeT i) {
            return a[i];
          }),
          horizontalSum(a), horizontalSumv(a), L"horizontalSum"
      );
      expect(
          over([&](const ASizeT i) {
            return a[i] * b[i];
          }),
          dot(a, b), dotv(a, b), L"dot"
      );
      expect(lengthA, length(a), lengthv(a), L"length");
      expect(1.0 / lengthA, rlength(a), rlengthv(a), L"rlength");
      expect(
          std::sqrt(over([&](const ASizeT i) {
            return (a[i] - b[i]) * (a[i] - b[i]);
          })),
          distance(a, b), distancev(a, b), L"distance"
      );
      const auto unit = normalize(a);
      Assert::AreEqual(1.0, length(unit), 1e-15, L"normalized length", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < v_f64_8::SIZE; ++i) {
        Assert::AreEqual(a[i] / lengthA, unit[i], 1e-15, L"normalize", LINE_INFO());
      }
    }

    TEST_METHOD(findsTheExtremeLanes) {
      for (auto lane = Zero<ASizeT>(); lane < v_f64_8::SIZE; ++lane) {
        const auto single = lanesOf<v_f64_8>([&](const ASizeT i) {
          return i == lane ? 9.0 : static_cast<Float_64>(i);
        });
        Assert::AreEqual(9.0, max(single), L"max", LINE_INFO());
        Assert::AreEqual(-9.0, min(-single), L"min", LINE_INFO());
        // the highest of several equal ones
        const auto peak = lanesOf<v_f64_8>([&](const ASizeT i) {
          return i <= lane && i % 2 == lane % 2 ? 9.0 : 1.0;
        });
        Assert::AreEqual(lane, argmax(peak), L"argmax", LINE_INFO());
        Assert::AreEqual(lane, argmin(-peak), L"argmin", LINE_INFO());
      }
    }

    TEST_METHOD(testsSignBits) {
      for (auto mask = 0; mask < 256; ++mask) {
        const auto v = lanesOf<v_f64_8>([&](const ASizeT i) {
          return (mask >> i & 1) != 0 ? -0.0 : 1.0;
        });
        Assert::AreEqual(Int_64{mask}, isNegative(v), L"isNegative", LINE_INFO());
        Assert::AreEqual(mask != 0, anyTrue(v), L"anyTrue", LINE_INFO());
        Assert::AreEqual(mask != 255, anyFalse(v), L"anyFalse", LINE_INFO());
        Assert::AreEqual(mask == 255, allTrue(v), L"allTrue", LINE_INFO());
        Assert::AreEqual(mask == 0, allFalse(v), L"allFalse", LINE_INFO());
      }
    }

    TEST_METHOD(findsNaNPerLane) {
      for (auto lane = Zero<ASizeT>(); lane < v_f64_8::SIZE; ++lane) {
        const auto v = lanesOf<v_f64_8>([&](const ASizeT i) {
          return i == lane ? NotANumber<Float_64>() : 1.0;
        });
        const auto expected = [&](const ASizeT i) {
          return laneMask(i == lane);
        };
        assertLanes(expected, isNaN(v), L"isNaN", LINE_INFO());
        assertLanes(expected, isNaN(v, One<v_f64_8>()), L"isNaN of the first", LINE_INFO());
        assertLanes(expected, isNaN(One<v_f64_8>(), v), L"isNaN of the second", LINE_INFO());
      }
    }

    TEST_METHOD(reflects) {
      const v_f64_8 incident(1.0, -1.0, 0.0, 0.0);
      const v_f64_8 normal(0.0, 1.0, 0.0, 0.0);
      const v_f64_8 expected(1.0, 1.0, 0.0, 0.0);
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          reflect(incident, normal), L"reflect", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          reflect(incident, normal, dotv(normal, incident)), L"reflect with NdotI", LINE_INFO()
      );
    }

    TEST_METHOD(refracts) {
      // at 45 degrees: the sine of the refracted angle is the ratio times the incident one's
      const auto diagonal = std::sqrt(0.5);
      const v_f64_8 normal(0.0, 1.0, 0.0, 0.0);
      const v_f64_8 entering(diagonal, -diagonal, 0.0, 0.0);
      const v_f64_8 leaving(diagonal, diagonal, 0.0, 0.0);
      const v_f64_8 eta(0.5, 1.2, 0.0, 0.0);
      const auto expect = [](const Float_64 sine, const Float_64 side, const v_f64_8 &actual,
                             const wchar_t *const message) {
        const v_f64_8 expected(sine, side * std::sqrt(1.0 - sine * sine), 0.0, 0.0);
        for (auto i = Zero<ASizeT>(); i < v_f64_8::SIZE; ++i) {
          Assert::AreEqual(expected[i], actual[i], 1e-15, message, LINE_INFO());
        }
      };
      expect(0.5 * diagonal, -1.0, refractEta(entering, normal, v_f64_8(0.5)), L"refractEta");
      expect(0.5 * diagonal, -1.0, refract(entering, normal, eta), L"entering");
      expect(1.2 * diagonal, 1.0, refract(leaving, normal, eta), L"leaving");

      const auto front = replaceX1(Zero<v_i64_8>(), Int_64{-1});
      const auto back = replaceX2(Zero<v_i64_8>(), Int_64{-1});
      expect(0.5 * diagonal, -1.0, refract(front, entering, normal, eta), L"front faces");
      expect(1.2 * diagonal, 1.0, refract(back, leaving, normal, eta), L"back faces");
      expect(0.5 * diagonal, -1.0, refract(Zero<v_i64_8>(), entering, normal, eta), L"no culling");

      assertLanes(
          [&](ASizeT) {
            return 0.0;
          },
          refractEta(entering, normal, v_f64_8(1.5)), L"total internal reflection", LINE_INFO()
      );
    }

    TEST_METHOD(gathersTheTablesElementsByTheirIndices) {
      alignas(YMM_ALIGNMENT) std::array<v_f64_8::ValueType, 12> table{};
      for (ASizeT i = 0; i < table.size(); ++i) {
        table[i] = 10.0 * static_cast<v_f64_8::ValueType>(i) + 0.5;
      }
      const v_i64_8 indices{11, 0, 7, 7, 3, 10, 1, 5};
      const auto actual = gather(table.data(), indices);
      for (ASizeT lane = 0; lane < v_f64_8::SIZE; ++lane) {
        Assert::AreEqual(table[static_cast<ASizeT>(indices[lane])], actual[lane], L"lane", LINE_INFO());
      }
    }
  };
}
