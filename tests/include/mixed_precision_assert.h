#pragma once

#include <CppUnitTest.h>

#include <concepts>
#include <type_traits>

namespace test_support {
  template <typename T>
  concept Number = std::is_arithmetic_v<T> && !std::same_as<T, bool>;

  // Microsoft's Assert, which also compares numbers of different types: in their common type. The tests are written
  // for single precision, with float and int literals, which meet doubles and 64-bit integers in the high-precision
  // build (VECTORIZATION_HIGH_PRECISION). Values of one type compare as with Microsoft's.
  struct Assert : Microsoft::VisualStudio::CppUnitTestFramework::Assert {
    using Base = Microsoft::VisualStudio::CppUnitTestFramework::Assert;
    using Base::AreEqual;
    using Base::AreNotEqual;

    template <Number E, Number A>
      requires(!std::same_as<E, A>)
    static void AreEqual(
        const E expected, const A actual, const wchar_t *message = nullptr, const __LineInfo *pLineInfo = nullptr
    ) {
      using T = std::common_type_t<E, A>;
      Base::AreEqual<T>(static_cast<T>(expected), static_cast<T>(actual), message, pLineInfo);
    }

    template <std::floating_point E, std::floating_point A, std::floating_point T>
      requires(!(std::same_as<E, A> && std::same_as<A, T>))
    static void AreEqual(
        const E expected, const A actual, const T tolerance, const wchar_t *message = nullptr,
        const __LineInfo *pLineInfo = nullptr
    ) {
      using C = std::common_type_t<E, A, T>;
      Base::AreEqual(static_cast<C>(expected), static_cast<C>(actual), static_cast<C>(tolerance), message, pLineInfo);
    }

    template <Number E, Number A>
      requires(!std::same_as<E, A>)
    static void AreNotEqual(
        const E notExpected, const A actual, const wchar_t *message = nullptr, const __LineInfo *pLineInfo = nullptr
    ) {
      using T = std::common_type_t<E, A>;
      Base::AreNotEqual<T>(static_cast<T>(notExpected), static_cast<T>(actual), message, pLineInfo);
    }

    template <std::floating_point E, std::floating_point A, std::floating_point T>
      requires(!(std::same_as<E, A> && std::same_as<A, T>))
    static void AreNotEqual(
        const E notExpected, const A actual, const T tolerance, const wchar_t *message = nullptr,
        const __LineInfo *pLineInfo = nullptr
    ) {
      using C = std::common_type_t<E, A, T>;
      Base::AreNotEqual(
          static_cast<C>(notExpected), static_cast<C>(actual), static_cast<C>(tolerance), message, pLineInfo
      );
    }
  };
}
