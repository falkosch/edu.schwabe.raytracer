#include "vectorization/v_f64_4/constants.h"

#include "vectorization/v_f64_4/blends.h"

namespace vectorization {
  template <>
  v_f64_4 Zero<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<v_f64_4::PackedType>();
#else
    return {{Zero<v_f64_4::HalfPackedType>(), Zero<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 One<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return One<v_f64_4::PackedType>();
#else
    return {{One<v_f64_4::HalfPackedType>(), One<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 Two<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Two<v_f64_4::PackedType>();
#else
    return {{Two<v_f64_4::HalfPackedType>(), Two<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 Half<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Half<v_f64_4::PackedType>();
#else
    return {{Half<v_f64_4::HalfPackedType>(), Half<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 NegativeOne<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return NegativeOne<v_f64_4::PackedType>();
#else
    return {{NegativeOne<v_f64_4::HalfPackedType>(), NegativeOne<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 NegativeTwo<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return NegativeTwo<v_f64_4::PackedType>();
#else
    return {{NegativeTwo<v_f64_4::HalfPackedType>(), NegativeTwo<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 NegativeZero<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return NegativeZero<v_f64_4::PackedType>();
#else
    return {{NegativeZero<v_f64_4::HalfPackedType>(), NegativeZero<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 Epsilon<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Epsilon<v_f64_4::PackedType>();
#else
    return {{Epsilon<v_f64_4::HalfPackedType>(), Epsilon<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 Infinity<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Infinity<v_f64_4::PackedType>();
#else
    return {{Infinity<v_f64_4::HalfPackedType>(), Infinity<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 NegativeInfinity<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return NegativeInfinity<v_f64_4::PackedType>();
#else
    return {{NegativeInfinity<v_f64_4::HalfPackedType>(), NegativeInfinity<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 NotANumber<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return NotANumber<v_f64_4::PackedType>();
#else
    return {{NotANumber<v_f64_4::HalfPackedType>(), NotANumber<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 OneHalf<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return OneHalf<v_f64_4::PackedType>();
#else
    return {{OneHalf<v_f64_4::HalfPackedType>(), OneHalf<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 Pi<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Pi<v_f64_4::PackedType>();
#else
    return {{Pi<v_f64_4::HalfPackedType>(), Pi<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 ReciprocalPi<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return ReciprocalPi<v_f64_4::PackedType>();
#else
    return {{ReciprocalPi<v_f64_4::HalfPackedType>(), ReciprocalPi<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 DegreeToRadian<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return DegreeToRadian<v_f64_4::PackedType>();
#else
    return {{DegreeToRadian<v_f64_4::HalfPackedType>(), DegreeToRadian<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 RadianToDegree<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return RadianToDegree<v_f64_4::PackedType>();
#else
    return {{RadianToDegree<v_f64_4::HalfPackedType>(), RadianToDegree<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 RadianToUniform<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return RadianToUniform<v_f64_4::PackedType>();
#else
    return {{RadianToUniform<v_f64_4::HalfPackedType>(), RadianToUniform<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 SelfOcclusionEpsilon<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return SelfOcclusionEpsilon<v_f64_4::PackedType>();
#else
    return {{SelfOcclusionEpsilon<v_f64_4::HalfPackedType>(), SelfOcclusionEpsilon<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 Sin45<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Sin45<v_f64_4::PackedType>();
#else
    return {{Sin45<v_f64_4::HalfPackedType>(), Sin45<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 MaskAll<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskAll<v_f64_4::PackedType>();
#else
    return {{MaskAll<v_f64_4::HalfPackedType>(), MaskAll<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 MaskNone<v_f64_4>() noexcept {
    return Zero<v_f64_4>();
  }
  template <>
  v_f64_4 MaskX<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskX<v_f64_4::PackedType>();
#else
    return blend<true, false, false, false>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskXY<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskXY<v_f64_4::PackedType>();
#else
    return blend<true, true, false, false>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskXYZ<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskXYZ<v_f64_4::PackedType>();
#else
    return blend<true, true, true, false>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskXYZW<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskXYZW<v_f64_4::PackedType>();
#else
    return blend<true, true, true, true>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskY<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskY<v_f64_4::PackedType>();
#else
    return blend<false, true, false, false>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskYZ<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskYZ<v_f64_4::PackedType>();
#else
    return blend<false, true, true, false>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskYZW<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskYZW<v_f64_4::PackedType>();
#else
    return blend<false, true, true, true>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskZ<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskZ<v_f64_4::PackedType>();
#else
    return blend<false, false, true, false>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskZW<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskZW<v_f64_4::PackedType>();
#else
    return blend<false, false, true, true>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 MaskW<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskW<v_f64_4::PackedType>();
#else
    return blend<false, false, false, true>(Zero<v_f64_4>(), MaskAll<v_f64_4>());
#endif
  }

  template <>
  v_f64_4 OneX<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return OneX<v_f64_4::PackedType>();
#else
    return {{OneX<v_f64_4::HalfPackedType>(), Zero<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 OneY<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return OneY<v_f64_4::PackedType>();
#else
    return {{OneY<v_f64_4::HalfPackedType>(), Zero<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 OneZ<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return OneZ<v_f64_4::PackedType>();
#else
    return {{Zero<v_f64_4::HalfPackedType>(), OneX<v_f64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_f64_4 OneW<v_f64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return OneW<v_f64_4::PackedType>();
#else
    return {{Zero<v_f64_4::HalfPackedType>(), OneY<v_f64_4::HalfPackedType>()}};
#endif
  }
}
