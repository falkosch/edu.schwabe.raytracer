#include "vectorization/v_f64_4x4.h"

#include "vectorization/v_f64_4/swizzles.h"
#include "vectorization/v_f64_4x4/functions.h"

namespace vectorization {
  v_f64_4x4::v_f64_4x4() noexcept = default;

  v_f64_4x4::v_f64_4x4(
      const PackedType &soaXIn, const PackedType &soaYIn, const PackedType &soaZIn, const PackedType &soaWIn
  ) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn), soaW(soaWIn) {
  }

  v_f64_4x4::v_f64_4x4(
      const SOAVectorType &soaXIn, const SOAVectorType &soaYIn, const SOAVectorType &soaZIn, const SOAVectorType &soaWIn
  ) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn), soaW(soaWIn) {
  }

  // broadcasting aos vector into its soa vectors
  v_f64_4x4::v_f64_4x4(const AOSVectorType &aos) noexcept {
    const auto pairXYXY = xyxy(aos);
    const auto pairZWZW = zwzw(aos);
    soaX = xxzz(pairXYXY);
    soaY = yyww(pairXYXY);
    soaZ = xxzz(pairZWZW);
    soaW = yyww(pairZWZW);
  }

  v_f64_4x4::v_f64_4x4(const AOSVectorType *const vectors) noexcept {
    // the vectors as soa vectors, transposed: lane i of the soa vectors is vectors[i]
    *this = transpose(v_f64_4x4(vectors[0], vectors[1], vectors[2], vectors[3]));
  }

  v_f64_4x4::v_f64_4x4(const ValueType *const values) noexcept
      : soaX(values + VectorIndices::X * SIZE_SOA), soaY(values + VectorIndices::Y * SIZE_SOA),
        soaZ(values + VectorIndices::Z * SIZE_SOA), soaW(values + VectorIndices::W * SIZE_SOA) {
  }

  void store(const v_f64_4x4 &src, v_f64_4x4::AOSVectorType *const dst) noexcept {
    const auto vectors = transpose(src);
    dst[0] = vectors.soaX;
    dst[1] = vectors.soaY;
    dst[2] = vectors.soaZ;
    dst[3] = vectors.soaW;
  }
}
