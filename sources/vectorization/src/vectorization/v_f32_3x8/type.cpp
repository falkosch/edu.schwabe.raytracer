#include "vectorization/v_f32_3x8.h"

#include "vectorization/v_f32_4/swizzles.h"
#include "vectorization/v_f32_4/type.h"
#include "vectorization/v_f32_4x4/functions.h"
#include "vectorization/v_f32_4x4/type.h"
#include "vectorization/v_f32_8/accessors.h"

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
    const auto lower = transpose(
        v_f32_4x4(vectors[0].components, vectors[1].components, vectors[2].components, vectors[3].components)
    );
    const auto upper = transpose(
        v_f32_4x4(
            vectors[HALF].components, vectors[HALF + 1].components, vectors[HALF + 2].components,
            vectors[HALF + 3].components
        )
    );
    soaX = SOAVectorType(lower.soaX, upper.soaX);
    soaY = SOAVectorType(lower.soaY, upper.soaY);
    soaZ = SOAVectorType(lower.soaZ, upper.soaZ);
  }

  v_f32_3x8::v_f32_3x8(const ValueType *const values) noexcept
      : soaX(values + VectorIndices::X * SIZE_SOA), soaY(values + VectorIndices::Y * SIZE_SOA),
        soaZ(values + VectorIndices::Z * SIZE_SOA) {
  }

  void store(const v_f32_3x8 &src, v_f32_3x8::AOSVectorType *const dst) noexcept {
    // each half's components as the soa vectors of a v_f32_4x4, transposed: its soa vectors are the vectors (with
    // 0 in their fourth lane)
    const auto storeHalf = [](const v_f32_4 &x, const v_f32_4 &y, const v_f32_4 &z,
                              v_f32_3x8::AOSVectorType *const vectors) noexcept {
      const auto transposed = transpose(v_f32_4x4(x, y, z, Zero<v_f32_4>()));
      vectors[0] = transposed.soaX.components;
      vectors[1] = transposed.soaY.components;
      vectors[2] = transposed.soaZ.components;
      vectors[3] = transposed.soaW.components;
    };
    storeHalf(lowerHalf(src.soaX), lowerHalf(src.soaY), lowerHalf(src.soaZ), dst);
    storeHalf(upperHalf(src.soaX), upperHalf(src.soaY), upperHalf(src.soaZ), dst + HALF);
  }
}
