#include "vectorization/v_f32_3x8.h"

#include "vectorization/v_f32_4/swizzles.h"
#include "vectorization/v_f32_4/type.h"
#include "vectorization/v_f32_4x4/functions.h"
#include "vectorization/v_f32_4x4/type.h"

#include "vectorization/constants/values.h"

namespace vectorization {
  namespace {
    constexpr ASizeT HALF = v_f32_4::SIZE;
  }

  v_f32_3x8::v_f32_3x8() noexcept = default;

  v_f32_3x8::v_f32_3x8(const PackedType &soaXIn, const PackedType &soaYIn, const PackedType &soaZIn) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn) {
  }

  v_f32_3x8::v_f32_3x8(
      const SOAVectorType &soaXIn, const SOAVectorType &soaYIn, const SOAVectorType &soaZIn
  ) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn) {
  }

  // broadcasting aos vector into its soa vectors
  v_f32_3x8::v_f32_3x8(const AOSVectorType &aos) noexcept {
    const auto vector = v_f32_4(aos.components);
    soaX = SOAVectorType(xxxx(vector));
    soaY = SOAVectorType(yyyy(vector));
    soaZ = SOAVectorType(zzzz(vector));
  }

  v_f32_3x8::v_f32_3x8(const AOSVectorType *const vectors) noexcept {
    // each half's four vectors as the soa vectors of a v_f32_4x4, transposed: its soa vectors are the components'
    // lanes (the fourth takes the vectors' unspecified lanes and is dropped)
    alignas(YMM_ALIGNMENT) ValueType lanesX[SIZE_SOA];
    alignas(YMM_ALIGNMENT) ValueType lanesY[SIZE_SOA];
    alignas(YMM_ALIGNMENT) ValueType lanesZ[SIZE_SOA];
    for (ASizeT half = 0; half < SIZE_SOA; half += HALF) {
      const auto components = transpose(
          v_f32_4x4(
              vectors[half].components, vectors[half + 1].components, vectors[half + 2].components,
              vectors[half + 3].components
          )
      );
      store(components.soaX, lanesX + half);
      store(components.soaY, lanesY + half);
      store(components.soaZ, lanesZ + half);
    }
    soaX = SOAVectorType(lanesX);
    soaY = SOAVectorType(lanesY);
    soaZ = SOAVectorType(lanesZ);
  }

  v_f32_3x8::v_f32_3x8(const ValueType *const values) noexcept
      : soaX(values + VectorIndices::X * SIZE_SOA), soaY(values + VectorIndices::Y * SIZE_SOA),
        soaZ(values + VectorIndices::Z * SIZE_SOA) {
  }

  void store(const v_f32_3x8 &src, v_f32_3x8::AOSVectorType *const dst) noexcept {
    // each half's components as the soa vectors of a v_f32_4x4, transposed: its soa vectors are the vectors (with
    // 0 in their fourth lane)
    alignas(YMM_ALIGNMENT) v_f32_3x8::ValueType lanesX[v_f32_3x8::SIZE_SOA];
    alignas(YMM_ALIGNMENT) v_f32_3x8::ValueType lanesY[v_f32_3x8::SIZE_SOA];
    alignas(YMM_ALIGNMENT) v_f32_3x8::ValueType lanesZ[v_f32_3x8::SIZE_SOA];
    store(src.soaX, lanesX);
    store(src.soaY, lanesY);
    store(src.soaZ, lanesZ);
    for (ASizeT half = 0; half < v_f32_3x8::SIZE_SOA; half += HALF) {
      const auto vectors = transpose(
          v_f32_4x4(v_f32_4(lanesX + half), v_f32_4(lanesY + half), v_f32_4(lanesZ + half), Zero<v_f32_4>())
      );
      dst[half] = vectors.soaX.components;
      dst[half + 1] = vectors.soaY.components;
      dst[half + 2] = vectors.soaZ.components;
      dst[half + 3] = vectors.soaW.components;
    }
  }
}
