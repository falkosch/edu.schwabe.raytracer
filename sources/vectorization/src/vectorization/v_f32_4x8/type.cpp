#include "vectorization/v_f32_4x8.h"

#include "vectorization/v_f32_4/swizzles.h"
#include "vectorization/v_f32_4/type.h"
#include "vectorization/v_f32_4x4/type.h"
#include "vectorization/v_f32_8/accessors.h"

namespace vectorization {
  namespace {
    constexpr ASizeT HALF = v_f32_4::SIZE;
  }

  v_f32_4x8::v_f32_4x8() noexcept = default;

  v_f32_4x8::v_f32_4x8(
      const PackedType &soaXIn, const PackedType &soaYIn, const PackedType &soaZIn, const PackedType &soaWIn
  ) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn), soaW(soaWIn) {
  }

  v_f32_4x8::v_f32_4x8(
      const SOAVectorType &soaXIn, const SOAVectorType &soaYIn, const SOAVectorType &soaZIn, const SOAVectorType &soaWIn
  ) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn), soaW(soaWIn) {
  }

  // broadcasting aos vector into its soa vectors
  v_f32_4x8::v_f32_4x8(const AOSVectorType &aos) noexcept
      : soaX(xxxx(aos)), soaY(yyyy(aos)), soaZ(zzzz(aos)), soaW(wwww(aos)) {
  }

  v_f32_4x8::v_f32_4x8(const AOSVectorType *const vectors) noexcept {
    // each half's four vectors as a v_f32_4x4, which transposes them into its lanes
    const auto lower = v_f32_4x4(vectors);
    const auto upper = v_f32_4x4(vectors + HALF);
    soaX = SOAVectorType(lower.soaX, upper.soaX);
    soaY = SOAVectorType(lower.soaY, upper.soaY);
    soaZ = SOAVectorType(lower.soaZ, upper.soaZ);
    soaW = SOAVectorType(lower.soaW, upper.soaW);
  }

  v_f32_4x8::v_f32_4x8(const ValueType *const values) noexcept
      : soaX(values + VectorIndices::X * SIZE_SOA), soaY(values + VectorIndices::Y * SIZE_SOA),
        soaZ(values + VectorIndices::Z * SIZE_SOA), soaW(values + VectorIndices::W * SIZE_SOA) {
  }

  void store(const v_f32_4x8 &src, v_f32_4x8::AOSVectorType *const dst) noexcept {
    // each half's components as the soa vectors of a v_f32_4x4, whose store transposes them into the vectors
    store(
        v_f32_4x4(lowerHalf(src.soaX), lowerHalf(src.soaY), lowerHalf(src.soaZ), lowerHalf(src.soaW)), dst
    );
    store(
        v_f32_4x4(upperHalf(src.soaX), upperHalf(src.soaY), upperHalf(src.soaZ), upperHalf(src.soaW)), dst + HALF
    );
  }
}
