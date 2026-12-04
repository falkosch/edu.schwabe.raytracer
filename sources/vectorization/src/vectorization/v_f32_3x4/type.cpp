#include "vectorization/v_f32_3x4.h"

#include "vectorization/v_f32_4/constants.h"
#include "vectorization/v_f32_4/swizzles.h"
#include "vectorization/v_f32_4x4/functions.h"
#include "vectorization/v_f32_4x4/type.h"

namespace vectorization {
  v_f32_3x4::v_f32_3x4() noexcept = default;

  v_f32_3x4::v_f32_3x4(const PackedType &soaXIn, const PackedType &soaYIn, const PackedType &soaZIn) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn) {
  }

  v_f32_3x4::v_f32_3x4(const SOAVectorType &soaXIn, const SOAVectorType &soaYIn, const SOAVectorType &soaZIn) noexcept
      : soaX(soaXIn), soaY(soaYIn), soaZ(soaZIn) {
  }

  // broadcasting aos vector into its soa vectors
  v_f32_3x4::v_f32_3x4(const AOSVectorType &aos) noexcept {
    const auto vector = v_f32_4(aos.components);
    soaX = xxxx(vector);
    soaY = yyyy(vector);
    soaZ = zzzz(vector);
  }

  v_f32_3x4::v_f32_3x4(const AOSVectorType *const vectors) noexcept {
    // the four vectors as the soa vectors of a v_f32_4x4, transposed: its soa vectors are the components' lanes (the
    // fourth takes the vectors' unspecified lanes and is dropped)
    const auto lanes = transpose(
        v_f32_4x4(vectors[0].components, vectors[1].components, vectors[2].components, vectors[3].components)
    );
    soaX = lanes.soaX;
    soaY = lanes.soaY;
    soaZ = lanes.soaZ;
  }

  v_f32_3x4::v_f32_3x4(const ValueType *const values) noexcept
      : soaX(values + VectorIndices::X * SIZE_SOA), soaY(values + VectorIndices::Y * SIZE_SOA),
        soaZ(values + VectorIndices::Z * SIZE_SOA) {
  }

  void store(const v_f32_3x4 &src, v_f32_3x4::AOSVectorType *const dst) noexcept {
    // the components as the soa vectors of a v_f32_4x4, transposed: its soa vectors are the vectors (with 0 in their
    // fourth lane)
    const auto vectors = transpose(v_f32_4x4(src.soaX, src.soaY, src.soaZ, Zero<v_f32_4>()));
    dst[0] = vectors.soaX.components;
    dst[1] = vectors.soaY.components;
    dst[2] = vectors.soaZ.components;
    dst[3] = vectors.soaW.components;
  }
}
