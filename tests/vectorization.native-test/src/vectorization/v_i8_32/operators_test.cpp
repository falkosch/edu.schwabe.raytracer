#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_i8_32_OperatorsTest) {
  public:
    // distinct values, negative in the odd lanes
    static v_i8_32 givenLanes() {
      return lanesOf<v_i8_32>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<Int_8>(i % 2 == 0 ? value : -value);
    }

    TEST_METHOD(negates) {
      forEachSample<v_i8_32>([](const v_i8_32 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return -static_cast<Int_64>(v[i]);
            },
            -v, L"-v", LINE_INFO()
        );
      });
    }

    TEST_METHOD(complementsBits) {
      forEachSample<v_i8_32>([](const v_i8_32 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return ~static_cast<Int_64>(v[i]);
            },
            ~v, L"~v", LINE_INFO()
        );
      });
    }

    TEST_METHOD(negatesLogically) {
      forEachSample<v_i8_32>([](const v_i8_32 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(v[i] == 0);
            },
            !v, L"!v", LINE_INFO()
        );
      });
    }

    TEST_METHOD(addsWithWrapAround) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a + b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a + b;
          },
          L"a + b", LINE_INFO()
      );
    }

    TEST_METHOD(subtractsWithWrapAround) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a - b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a - b;
          },
          L"a - b", LINE_INFO()
      );
    }

    TEST_METHOD(multipliesWithWrapAround) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a * b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a * b;
          },
          L"a * b", LINE_INFO()
      );
    }

    TEST_METHOD(dividesTruncating) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? 0 : a / b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a / b;
          },
          L"a / b", LINE_INFO()
      );
    }

    TEST_METHOD(remainderBelongsToTheDivision) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return b == 0 ? a : a % b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a % b;
          },
          L"a % b", LINE_INFO()
      );
    }

    TEST_METHOD(combinesBits) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a & b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a & b;
          },
          L"a & b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a | b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a | b;
          },
          L"a | b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return a ^ b;
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a ^ b;
          },
          L"a ^ b", LINE_INFO()
      );
    }

    TEST_METHOD(compares) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return laneMask(a < b);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a < b;
          },
          L"a < b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return laneMask(a > b);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a > b;
          },
          L"a > b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return laneMask(a <= b);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a <= b;
          },
          L"a <= b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return laneMask(a >= b);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a >= b;
          },
          L"a >= b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return laneMask(a == b);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a == b;
          },
          L"a == b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return laneMask(a != b);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a != b;
          },
          L"a != b", LINE_INFO()
      );
    }

    TEST_METHOD(shiftsLeftByACountPerLane) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return shiftedLeft(a, static_cast<UInt_8>(b), 8);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a << b;
          },
          L"a << b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return shiftedLeft(a, static_cast<UInt_8>(b), 8);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a << std::bit_cast<v_ui8_32>(b);
          },
          L"a << b of the other signedness", LINE_INFO()
      );
    }

    TEST_METHOD(shiftsLeftByOneCount) {
      for (const auto count : {0, 1, 2, 3, 5, 7, 8, 9, 14, 15, 16, 17, 31, 32, 64, 1000, -1}) {
        forEachSample<v_i8_32>([&](const v_i8_32 &v) {
          const auto expected = [&](const ASizeT i) {
            return shiftedLeft(v[i], static_cast<UInt_32>(count), 8);
          };
          assertLanes(expected, v << Int_32{count}, L"v << Int_32", LINE_INFO());
          assertLanes(expected, v << static_cast<UInt_32>(count), L"v << UInt_32", LINE_INFO());
        });
      }
    }

    TEST_METHOD(shiftsRightByACountPerLane) {
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return shiftedRight(a, static_cast<UInt_8>(b), 8);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a >> b;
          },
          L"a >> b", LINE_INFO()
      );
      assertForSamplePairs<v_i8_32>(
          [](const Int_64 a, const Int_64 b) {
            return shiftedRight(a, static_cast<UInt_8>(b), 8);
          },
          [](const v_i8_32 &a, const v_i8_32 &b) {
            return a >> std::bit_cast<v_ui8_32>(b);
          },
          L"a >> b of the other signedness", LINE_INFO()
      );
    }

    TEST_METHOD(shiftsRightByOneCount) {
      for (const auto count : {0, 1, 2, 3, 5, 7, 8, 9, 14, 15, 16, 17, 31, 32, 64, 1000, -1}) {
        forEachSample<v_i8_32>([&](const v_i8_32 &v) {
          const auto expected = [&](const ASizeT i) {
            return shiftedRight(v[i], static_cast<UInt_32>(count), 8);
          };
          assertLanes(expected, v >> Int_32{count}, L"v >> Int_32", LINE_INFO());
          assertLanes(expected, v >> static_cast<UInt_32>(count), L"v >> UInt_32", LINE_INFO());
        });
      }
    }

    TEST_METHOD(assignsResults) {
      const auto a = givenLanes();
      const auto b = lanesOf<v_i8_32>([](const ASizeT i) {
        return i % 5 + 1;
      });
      const auto assertAssigned = [](const v_i8_32 &expected, const v_i8_32 &returned, const v_i8_32 &assigned) {
        assertLanes(
            [&](const ASizeT i) {
              return expected[i];
            },
            assigned, L"assigned", LINE_INFO()
        );
        Assert::IsTrue(&returned == &assigned, L"returns the assigned vector", LINE_INFO());
      };
      v_i8_32 v;
      v = a;
      assertAssigned(a + b, v += b, v);
      v = a;
      assertAssigned(a - b, v -= b, v);
      v = a;
      assertAssigned(a * b, v *= b, v);
      v = a;
      assertAssigned(a / b, v /= b, v);
      v = a;
      assertAssigned(a % b, v %= b, v);
      v = a;
      assertAssigned(a & b, v &= b, v);
      v = a;
      assertAssigned(a | b, v |= b, v);
      v = a;
      assertAssigned(a ^ b, v ^= b, v);
      v = a;
      assertAssigned(a << b, v <<= b, v);
      v = a;
      assertAssigned(a >> b, v >>= b, v);
      v = a;
      assertAssigned(a << Int_32{2}, v <<= Int_32{2}, v);
      v = a;
      assertAssigned(a << UInt_32{2}, v <<= UInt_32{2}, v);
      v = a;
      assertAssigned(a << std::bit_cast<v_ui8_32>(b), v <<= std::bit_cast<v_ui8_32>(b), v);
      v = a;
      assertAssigned(a >> Int_32{2}, v >>= Int_32{2}, v);
      v = a;
      assertAssigned(a >> UInt_32{2}, v >>= UInt_32{2}, v);
      v = a;
      assertAssigned(a >> std::bit_cast<v_ui8_32>(b), v >>= std::bit_cast<v_ui8_32>(b), v);
    }

    TEST_METHOD(streamsNumbers) {
      std::ostringstream stream;
      stream << givenLanes();
      Assert::AreEqual(
          std::string(
              "{1, -2, 3, -4, 5, -6, 7, -8, 9, -10, 11, -12, 13, -14, 15, -16, 17, -18, 19, -20, 21, -22, 23, -24, 25, "
              "-26, 27, -28, 29, -30, 31, -32}"
          ),
          stream.str(), L"stream", LINE_INFO()
      );
    }
  };
}
