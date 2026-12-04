#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_OperatorsTest) {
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
              return a[i] + b[i];
            },
            a + b, L"+", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] - b[i];
            },
            a - b, L"-", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] * b[i];
            },
            a * b, L"*", LINE_INFO()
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
      forSamples([](const v_ui64_8 &a, const v_ui64_8 &b, const v_ui64_8 &c) {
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
      forSamples([](const v_ui64_8 &a, const v_ui64_8 &, const v_ui64_8 &) {
        for (const auto count : {0, 1, 13, 31, 32, 63}) {
          const auto left = [&](const ASizeT i) {
            return a[i] << count;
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
      const v_ui64_8 counts(
          UInt_64{0}, UInt_64{1}, UInt_64{5}, UInt_64{31}, UInt_64{32}, UInt_64{33}, UInt_64{62}, UInt_64{63}
      );
      forSamples([&](const v_ui64_8 &a, const v_ui64_8 &, const v_ui64_8 &) {
        assertLanes(
            [&](const ASizeT i) {
              return a[i] << counts[i];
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
      const v_ui64_8 given(
          UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, 1ULL << 63
      );
      const v_ui64_8 other(UInt_64{3});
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
      stream << v_ui64_8(
          UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7},
          std::numeric_limits<UInt_64>::max()
      );
      Assert::AreEqual(
          std::string("{1, 2, 3, 4, 5, 6, 7, 18446744073709551615}"), stream.str(), L"stream", LINE_INFO()
      );
    }
  };
}
