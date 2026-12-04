#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_i64_8_OperatorsTest) {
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
              return bits(a[i]) + bits(b[i]);
            },
            a + b, L"+", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return bits(a[i]) - bits(b[i]);
            },
            a - b, L"-", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return bits(a[i]) * bits(b[i]);
            },
            a * b, L"*", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return 0 - bits(a[i]);
            },
            -a, L"negation", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return ~a[i];
            },
            ~a, L"~", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(a[i] == 0);
            },
            !a, L"!", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] & b[i];
            },
            a & b, L"&", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] | b[i];
            },
            a | b, L"|", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] ^ b[i];
            },
            a ^ b, L"^", LINE_INFO()
        );
      });
    }

    TEST_METHOD(comparesLaneByLane) {
      forSamples([](const v_i64_8 &a, const v_i64_8 &b, const v_i64_8 &c) {
        static_cast<void>(c);
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(a[i] < b[i]);
            },
            a < b, L"<", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(a[i] > b[i]);
            },
            a > b, L">", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(a[i] == b[i]);
            },
            a == b, L"==", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(a[i] != b[i]);
            },
            a != b, L"!=", LINE_INFO()
        );
      });
    }

    TEST_METHOD(shiftsByACount) {
      forSamples([](const v_i64_8 &a, const v_i64_8 &, const v_i64_8 &) {
        for (const auto count : {0, 1, 13, 31, 32, 63}) {
          const auto left = [&](const ASizeT i) {
            return shiftedLeft(a[i], count, 64);
          };
          const auto right = [&](const ASizeT i) {
            return a[i] >> count;
          };
          assertLanes(left, a << static_cast<Int_64>(count), L"<< Int_64", LINE_INFO());
          assertLanes(left, a << static_cast<UInt_64>(count), L"<< UInt_64", LINE_INFO());
          assertLanes(right, a >> static_cast<Int_64>(count), L">> Int_64", LINE_INFO());
          assertLanes(right, a >> static_cast<UInt_64>(count), L">> UInt_64", LINE_INFO());
        }
      });
    }

    TEST_METHOD(shiftsByTheLanesCounts) {
      const v_i64_8 counts(Int_64{0}, Int_64{1}, Int_64{5}, Int_64{31}, Int_64{32}, Int_64{33}, Int_64{62}, Int_64{63});
      forSamples([&](const v_i64_8 &a, const v_i64_8 &, const v_i64_8 &) {
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], bits(counts[i]), 64);
            },
            a << counts, L"<<", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> counts[i];
            },
            a >> counts, L">>", LINE_INFO()
        );
      });
    }

    TEST_METHOD(assigns) {
      const v_i64_8 given(Int_64{1}, Int_64{-2}, Int_64{3}, Int_64{-4}, Int_64{5}, Int_64{-6}, Int_64{7}, Int_64{-8});
      const v_i64_8 other(Int_64{3});
      auto v = given;
      v = given;
      Assert::IsTrue(&v == &(v += other), L"+= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given + other) == v), L"+=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v -= other), L"-= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given - other) == v), L"-=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v *= other), L"*= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given * other) == v), L"*=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v &= other), L"&= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given & other) == v), L"&=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v |= other), L"|= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given | other) == v), L"|=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v ^= other), L"^= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given ^ other) == v), L"^=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v <<= other), L"<<= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given << other) == v), L"<<=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v >>= other), L">>= returns its operand", LINE_INFO());
      Assert::IsTrue(allTrue((given >> other) == v), L">>=", LINE_INFO());
      v = given;
      v <<= Int_64{3};
      Assert::IsTrue(allTrue((given << other) == v), L"<<= Int_64", LINE_INFO());
      v = given;
      v <<= UInt_64{3};
      Assert::IsTrue(allTrue((given << other) == v), L"<<= UInt_64", LINE_INFO());
      v = given;
      v >>= Int_64{3};
      Assert::IsTrue(allTrue((given >> other) == v), L">>= Int_64", LINE_INFO());
      v = given;
      v >>= UInt_64{3};
      Assert::IsTrue(allTrue((given >> other) == v), L">>= UInt_64", LINE_INFO());
    }

    TEST_METHOD(writesToAStream) {
      std::ostringstream stream;
      stream << v_i64_8(Int_64{1}, Int_64{-2}, Int_64{3}, Int_64{4}, Int_64{5}, Int_64{6}, Int_64{7}, Int_64{8});
      Assert::AreEqual(std::string("{1, -2, 3, 4, 5, 6, 7, 8}"), stream.str(), L"stream", LINE_INFO());
    }
  };
}
