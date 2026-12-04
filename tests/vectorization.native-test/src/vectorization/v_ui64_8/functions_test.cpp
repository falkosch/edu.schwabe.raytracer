#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_FunctionsTest) {
  public:
    // values whose products, sums and differences overflow, and ordinary ones
    static constexpr std::array<UInt_64, 14> Samples{
        0,
        1,
        2,
        3,
        7,
        100,
        12345,
        1ULL << 31,
        1ULL << 32,
        0x123456789ABCDEFULL,
        0xFEDCBA9876543210ULL,
        1ULL << 63,
        std::numeric_limits<UInt_64>::max() - 1,
        std::numeric_limits<UInt_64>::max()
    };

    // vectors that bring each pair of the samples together in some lane
    template <typename Body>
    static void forSamples(const Body &body) {
      for (auto first = Zero<ASizeT>(); first < Samples.size() * Samples.size(); ++first) {
        body(
            lanesOf<v_ui64_8>([&](const ASizeT i) {
              return Samples[(first + i) / Samples.size() % Samples.size()];
            }),
            lanesOf<v_ui64_8>([&](const ASizeT i) {
              return Samples[(first + i) % Samples.size()];
            }),
            lanesOf<v_ui64_8>([&](const ASizeT i) {
              return Samples[(first * 5 + i * 3) % Samples.size()];
            })
        );
      }
    }

    TEST_METHOD(computesLaneByLane) {
      forSamples([](const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) {
        static_cast<void>(c);
        assertLanes(
            [&](const ASizeT i) {
              return ~a[i] & b[i];
            },
            andnot(a, b), L"andnot", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] * a[i];
            },
            sqr(a), L"sqr", LINE_INFO()
        );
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
              return std::max(b[i], std::min(a[i], c[i]));
            },
            clamp(a, b, c), L"clamp", LINE_INFO()
        );
      });
    }

    TEST_METHOD(multipliesAndAdds) {
      forSamples([](const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) {
        static_cast<void>(c);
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
              return 0 - a[i] * b[i] - c[i];
            },
            negativeMultiplySub(a, b, c), L"negativeMultiplySub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? a[i] - b[i] : a[i] + b[i];
            },
            addSubtract(a, b), L"addSubtract", LINE_INFO()
        );
      });
    }

    TEST_METHOD(takesRemainders) {
      const v_ui64_8 a(
          UInt_64{7}, UInt_64{7}, UInt_64{1ULL << 40}, UInt_64{0}, UInt_64{5}, UInt_64{12345678901},
          std::numeric_limits<UInt_64>::max(), UInt_64{1ULL << 63}
      );
      const v_ui64_8 b(
          UInt_64{3}, UInt_64{5}, UInt_64{1000}, UInt_64{9}, UInt_64{5}, UInt_64{1000}, UInt_64{7}, UInt_64{3}
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] % b[i];
          },
          modulo(a, b), L"modulo", LINE_INFO()
      );
    }

    TEST_METHOD(reducesAllLanes) {
      forSamples([](const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &) {
        const auto over = [](const auto &term) {
          UInt_64 sum = 0;
          for (auto i = Zero<ASizeT>(); i < v_ui64_8::SIZE; ++i) {
            sum += term(i);
          }
          return sum;
        };
        alignas(YMM_ALIGNMENT) std::array<UInt_64, v_ui64_8::SIZE> values;
        store(a, values.data());
        const auto expect = [](const UInt_64 expected, const UInt_64 scalar, const v_ui64_8 &vector,
                               const wchar_t *const message) {
          Assert::AreEqual(expected, scalar, message, LINE_INFO());
          assertLanes(
              [&](ASizeT) {
                return expected;
              },
              vector, message, LINE_INFO()
          );
        };
        expect(*std::ranges::min_element(values), min(a), minv(a), L"min");
        expect(*std::ranges::max_element(values), max(a), maxv(a), L"max");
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
        expect(
            over([&](const ASizeT i) {
              return a[i];
            }),
            length(a), lengthv(a), L"length"
        );
        expect(
            over([&](const ASizeT i) {
              return a[i] < b[i] ? b[i] - a[i] : a[i] - b[i];
            }),
            distance(a, b), distancev(a, b), L"distance"
        );
      });
    }

    TEST_METHOD(findsTheHighestOfTheExtremeLanes) {
      for (auto lane = Zero<ASizeT>(); lane < v_ui64_8::SIZE; ++lane) {
        // above 2^63 in the extreme lanes, which a signed comparison would take for negative
        const auto peak = lanesOf<v_ui64_8>([&](const ASizeT i) {
          return i <= lane && i % 2 == lane % 2 ? 1ULL << 63 | 9 : 1;
        });
        const auto valley = lanesOf<v_ui64_8>([&](const ASizeT i) {
          return i <= lane && i % 2 == lane % 2 ? 1 : 1ULL << 63 | 9;
        });
        Assert::AreEqual(lane, argmax(peak), L"argmax", LINE_INFO());
        Assert::AreEqual(lane, argmin(valley), L"argmin", LINE_INFO());
      }
    }

    TEST_METHOD(testsBits) {
      for (auto mask = 0; mask < 256; ++mask) {
        const auto v = lanesOf<v_ui64_8>([&](const ASizeT i) {
          return laneMask((mask >> i & 1) != 0);
        });
        Assert::AreEqual(mask != 0, anyTrue(v), L"anyTrue", LINE_INFO());
        Assert::AreEqual(mask != 255, anyFalse(v), L"anyFalse", LINE_INFO());
        Assert::AreEqual(mask == 255, allTrue(v), L"allTrue", LINE_INFO());
        Assert::AreEqual(mask == 0, allFalse(v), L"allFalse", LINE_INFO());
      }
      // bitwise: 1 has a bit set, but not all
      Assert::IsTrue(anyTrue(One<v_ui64_8>()) && anyFalse(One<v_ui64_8>()), L"some bits", LINE_INFO());
      Assert::IsFalse(allTrue(One<v_ui64_8>()) || allFalse(One<v_ui64_8>()), L"not all bits", LINE_INFO());
    }
  };
}
