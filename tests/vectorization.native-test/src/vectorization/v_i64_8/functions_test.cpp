#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_8_FunctionsTest) {
  public:
    // values whose products, sums and differences overflow, and ordinary ones
    static constexpr std::array<Int_64, 14> Samples{
        0,
        1,
        -1,
        2,
        -3,
        7,
        100,
        -12345,
        1LL << 31,
        -(1LL << 32),
        0x123456789ABCDEFLL,
        -0x76543210FEDCBA9LL,
        std::numeric_limits<Int_64>::max(),
        std::numeric_limits<Int_64>::min()
    };

    // vectors that bring each pair of the samples together in some lane
    template <typename Body>
    static void forSamples(const Body &body) {
      for (auto first = Zero<ASizeT>(); first < Samples.size() * Samples.size(); ++first) {
        body(
            lanesOf<v_i64_8>([&](const ASizeT i) {
              return Samples[(first + i) / Samples.size() % Samples.size()];
            }),
            lanesOf<v_i64_8>([&](const ASizeT i) {
              return Samples[(first + i) % Samples.size()];
            }),
            lanesOf<v_i64_8>([&](const ASizeT i) {
              return Samples[(first * 5 + i * 3) % Samples.size()];
            })
        );
      }
    }

    // the arithmetic that wraps around
    static UInt_64 bits(const Int_64 value) {
      return static_cast<UInt_64>(value);
    }

    TEST_METHOD(computesLaneByLane) {
      forSamples([](const v_i64_8 &a, const v_i64_8 &b, const v_i64_8 &c) {
        static_cast<void>(c);
        assertLanes(
            [&](const ASizeT i) {
              return ~a[i] & b[i];
            },
            andnot(a, b), L"andnot", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] < 0 ? 0 - bits(a[i]) : bits(a[i]);
            },
            abs(a), L"abs", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return bits(a[i]) * bits(a[i]);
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
      forSamples([](const v_i64_8 &a, const v_i64_8 &b, const v_i64_8 &c) {
        static_cast<void>(c);
        assertLanes(
            [&](const ASizeT i) {
              return bits(a[i]) * bits(b[i]) + bits(c[i]);
            },
            multiplyAdd(a, b, c), L"multiplyAdd", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return bits(a[i]) * bits(b[i]) - bits(c[i]);
            },
            multiplySub(a, b, c), L"multiplySub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? bits(a[i]) * bits(b[i]) - bits(c[i]) : bits(a[i]) * bits(b[i]) + bits(c[i]);
            },
            multiplyAddSub(a, b, c), L"multiplyAddSub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? bits(a[i]) * bits(b[i]) + bits(c[i]) : bits(a[i]) * bits(b[i]) - bits(c[i]);
            },
            multiplySubAdd(a, b, c), L"multiplySubAdd", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return bits(c[i]) - bits(a[i]) * bits(b[i]);
            },
            negativeMultiplyAdd(a, b, c), L"negativeMultiplyAdd", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return 0 - bits(a[i]) * bits(b[i]) - bits(c[i]);
            },
            negativeMultiplySub(a, b, c), L"negativeMultiplySub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i % 2 == 0 ? bits(a[i]) - bits(b[i]) : bits(a[i]) + bits(b[i]);
            },
            addSubtract(a, b), L"addSubtract", LINE_INFO()
        );
      });
    }

    TEST_METHOD(takesRemainders) {
      const v_i64_8 a(
          Int_64{7}, Int_64{-7}, Int_64{7}, Int_64{-7}, Int_64{1LL << 40}, Int_64{0}, Int_64{5}, Int_64{-12345678901}
      );
      const v_i64_8 b(Int_64{3}, Int_64{3}, Int_64{-3}, Int_64{-3}, Int_64{1000}, Int_64{9}, Int_64{5}, Int_64{1000});
      assertLanes(
          [&](const ASizeT i) {
            return a[i] % b[i];
          },
          modulo(a, b), L"modulo", LINE_INFO()
      );
    }

    TEST_METHOD(reducesAllLanes) {
      forSamples([](const v_i64_8 &a, const v_i64_8 &b, const v_i64_8 &) {
        const auto over = [](const auto &term) {
          UInt_64 sum = 0;
          for (auto i = Zero<ASizeT>(); i < v_i64_8::SIZE; ++i) {
            sum += term(i);
          }
          return static_cast<Int_64>(sum);
        };
        const auto magnitude = [](const UInt_64 value) {
          return static_cast<Int_64>(value) < 0 ? 0 - value : value;
        };
        alignas(YMM_ALIGNMENT) std::array<Int_64, v_i64_8::SIZE> values;
        store(a, values.data());
        const auto expect = [](const Int_64 expected, const Int_64 scalar, const v_i64_8 &vector,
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
              return bits(a[i]);
            }),
            horizontalSum(a), horizontalSumv(a), L"horizontalSum"
        );
        expect(
            over([&](const ASizeT i) {
              return bits(a[i]) * bits(b[i]);
            }),
            dot(a, b), dotv(a, b), L"dot"
        );
        expect(
            over([&](const ASizeT i) {
              return magnitude(bits(a[i]));
            }),
            length(a), lengthv(a), L"length"
        );
        expect(
            over([&](const ASizeT i) {
              return magnitude(bits(b[i]) - bits(a[i]));
            }),
            distance(a, b), distancev(a, b), L"distance"
        );
      });
    }

    TEST_METHOD(findsTheHighestOfTheExtremeLanes) {
      for (auto lane = Zero<ASizeT>(); lane < v_i64_8::SIZE; ++lane) {
        const auto peak = lanesOf<v_i64_8>([&](const ASizeT i) {
          return i <= lane && i % 2 == lane % 2 ? 9 : 1;
        });
        Assert::AreEqual(lane, argmax(peak), L"argmax", LINE_INFO());
        Assert::AreEqual(lane, argmin(-peak), L"argmin", LINE_INFO());
      }
    }

    TEST_METHOD(testsSignsAndBits) {
      for (auto mask = 0; mask < 256; ++mask) {
        const auto v = lanesOf<v_i64_8>([&](const ASizeT i) {
          return laneMask((mask >> i & 1) != 0);
        });
        Assert::AreEqual(Int_64{mask}, isNegative(v), L"isNegative", LINE_INFO());
        Assert::AreEqual(mask != 0, anyTrue(v), L"anyTrue", LINE_INFO());
        Assert::AreEqual(mask != 255, anyFalse(v), L"anyFalse", LINE_INFO());
        Assert::AreEqual(mask == 255, allTrue(v), L"allTrue", LINE_INFO());
        Assert::AreEqual(mask == 0, allFalse(v), L"allFalse", LINE_INFO());
      }
      // bitwise: 1 has a bit set, but not all
      Assert::IsTrue(anyTrue(One<v_i64_8>()) && anyFalse(One<v_i64_8>()), L"some bits", LINE_INFO());
      Assert::IsFalse(allTrue(One<v_i64_8>()) || allFalse(One<v_i64_8>()), L"not all bits", LINE_INFO());
    }

    TEST_METHOD(gathersTheTablesElementsByTheirIndices) {
      alignas(YMM_ALIGNMENT) std::array<v_i64_8::ValueType, 12> table{};
      for (ASizeT i = 0; i < table.size(); ++i) {
        table[i] = 5 - 10 * static_cast<v_i64_8::ValueType>(i);
      }
      const v_i64_8 indices{11, 0, 7, 7, 3, 10, 1, 5};
      const auto actual = gather(table.data(), indices);
      for (ASizeT lane = 0; lane < v_i64_8::SIZE; ++lane) {
        Assert::AreEqual(table[static_cast<ASizeT>(indices[lane])], actual[lane], L"lane", LINE_INFO());
      }
    }
  };
}
