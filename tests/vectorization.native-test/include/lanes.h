#pragma once

#include <CppUnitTest.h>
#include <vectorization.h>

#include <array>
#include <limits>
#include <string>
#include <utility>
#include <vector>

// Helpers for vectors of many integer lanes: compare them lane by lane with a scalar reference.
namespace vectorization::test {
  // The vector whose lane i is generate(i), wrapped around to the lane's type
  template <typename V, typename Generate>
  V lanesOf(const Generate &generate) {
    alignas(YMM_ALIGNMENT) std::array<typename V::ValueType, V::SIZE> values;
    for (auto i = Zero<ASizeT>(); i < V::SIZE; ++i) {
      values[i] = static_cast<typename V::ValueType>(generate(i));
    }
    return V(values.data());
  }

  // Lane i of actual has to be expected(i), wrapped around to the lane's type
  template <typename V, typename Expected>
  void assertLanes(
      const Expected &expected, const V &actual, const wchar_t *message,
      const Microsoft::VisualStudio::CppUnitTestFramework::__LineInfo *lineInfo
  ) {
    for (auto i = Zero<ASizeT>(); i < V::SIZE; ++i) {
      const auto expectedValue = static_cast<typename V::ValueType>(expected(i));
      if (expectedValue != actual[i]) {
        const auto text = std::wstring(message) + L": lane " + std::to_wstring(i) + L" expected "
                          + std::to_wstring(expectedValue) + L" actual " + std::to_wstring(actual[i]);
        Microsoft::VisualStudio::CppUnitTestFramework::Assert::Fail(text.c_str(), lineInfo);
      }
    }
  }

  // The set bits of all of v's lanes, at every intrinsics level (below AVX the packed type of a 256-bit type is a pair
  // of halves, which bitCount doesn't take)
  template <typename V>
  ASizeT laneBitCount(const V &v) {
    auto count = Zero<ASizeT>();
    for (auto i = Zero<ASizeT>(); i < V::SIZE; ++i) {
      count += bitCount(v[i]);
    }
    return count;
  }

  // Calls body.operator()<Index>() for the indices 0 to Count - 1
  template <ASizeT Count, typename Body>
  void forEachIndex(const Body &body) {
    [&]<ASizeT... Indices>(std::integer_sequence<ASizeT, Indices...>) {
      (body.template operator()<Indices>(), ...);
    }(std::make_integer_sequence<ASizeT, Count>{});
  }

  // All values of an 8-bit type; of the wider ones 0, the extremes, the powers of two, their neighbours and
  // complements, and a few others
  template <typename T>
  std::vector<T> sampleValues() {
    std::vector<T> values;
    if constexpr (sizeof(T) == 1) {
      for (auto value = 0; value < 256; ++value) {
        values.push_back(static_cast<T>(value));
      }
    } else {
      for (auto bit = 0; bit < static_cast<int>(8 * sizeof(T)); ++bit) {
        for (auto offset = -1; offset <= 1; ++offset) {
          const auto value = (Int_64{1} << bit) + offset;
          values.push_back(static_cast<T>(value));
          values.push_back(static_cast<T>(~value));
        }
      }
      for (const auto value : {10, 100, 181, 1000, 12345, 23170, 54321}) {
        values.push_back(static_cast<T>(value));
      }
    }
    return values;
  }

  // Calls body with vectors that have each sample value in each lane
  template <typename V, typename Body>
  void forEachSample(const Body &body) {
    const auto samples = sampleValues<typename V::ValueType>();
    for (auto first = Zero<ASizeT>(); first < samples.size(); ++first) {
      // neighbours in the vector aren't neighbours in the samples
      body(lanesOf<V>([&](const ASizeT i) {
        return samples[(first + i * 37) % samples.size()];
      }));
    }
  }

  // Calls body with vectors a and b that have each pair of sample values in some lane
  template <typename V, typename Body>
  void forEachSamplePair(const Body &body) {
    const auto samples = sampleValues<typename V::ValueType>();
    const auto pairs = samples.size() * samples.size();
    for (auto first = Zero<ASizeT>(); first < pairs; first += V::SIZE) {
      body(
          lanesOf<V>([&](const ASizeT i) {
            return samples[(first + i) % pairs / samples.size()];
          }),
          lanesOf<V>([&](const ASizeT i) {
            return samples[(first + i) % samples.size()];
          })
      );
    }
  }

  // Compares operation(a, b) with reference(lane of a, lane of b), which takes and returns 64-bit integers
  template <typename V, typename Operation, typename Reference>
  void assertForSamplePairs(
      const Reference &reference, const Operation &operation, const wchar_t *message,
      const Microsoft::VisualStudio::CppUnitTestFramework::__LineInfo *lineInfo
  ) {
    forEachSamplePair<V>([&](const V &a, const V &b) {
      const V actual = operation(a, b);
      assertLanes(
          [&](const ASizeT i) {
            return reference(static_cast<Int_64>(a[i]), static_cast<Int_64>(b[i]));
          },
          actual, message, lineInfo
      );
    });
  }

  // A comparison's result as a lane of the mask
  inline Int_64 laneMask(const bool condition) {
    return condition ? -1 : 0;
  }

  // The shifts of a lane with the given number of bits: a count of at least that many leaves 0 or the sign
  inline Int_64 shiftedLeft(const Int_64 value, const UInt_64 count, const int bits) {
    return count < static_cast<UInt_64>(bits) ? static_cast<Int_64>(static_cast<UInt_64>(value) << count) : 0;
  }

  inline Int_64 shiftedRight(const Int_64 value, const UInt_64 count, const int bits) {
    return value >> (count < static_cast<UInt_64>(bits) ? count : bits);
  }
}
