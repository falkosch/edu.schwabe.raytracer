#pragma once

#include <cstddef>
#include <type_traits>

namespace vectorization::test {
  // Returns value unchanged but hides it from the optimizer. The compiler may fold arithmetic on compile-time
  // constants, and not always with IEEE rules (MSVC drops x + 0, also under /fp:precise). Tests that
  // check the IEEE behaviour of the SIMD instructions for special values (-0, inf, NaN) pass their operands through
  // opaque() so the operation is executed at runtime.
  template <typename T>
  T opaque(const T &value) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    volatile unsigned char bytes[sizeof(T)];
    const auto *source = reinterpret_cast<const unsigned char *>(&value);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
      bytes[i] = source[i];
    }
    T result{};
    auto *target = reinterpret_cast<unsigned char *>(&result);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
      target[i] = bytes[i];
    }
    return result;
  }
}
