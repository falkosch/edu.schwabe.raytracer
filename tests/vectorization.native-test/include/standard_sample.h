#pragma once

#include <vectorization.h>

#include <array>
#include <limits>

namespace vectorization::test {
  struct StandardSample {
    // Float constants suitable for exp/log testing: excludes edge cases (zero, infinity,
    // max/lowest, NaN) where the vectorized sse_mathfun implementation intentionally
    // deviates from std::exp/std::log. Those edge cases are tested separately.
    static constexpr ASizeT TranscendentalFloatConstantsSize = 28;

    template <typename T>
    static std::array<T, TranscendentalFloatConstantsSize> transcendentalFloatConstants() {
      return {
          Half<T>(),
          -Half<T>(),
          One<T>(),
          NegativeOne<T>(),
          OneHalf<T>(),
          -OneHalf<T>(),

          Two<T>(),
          NegativeTwo<T>(),
          Pi<T>(),
          -Pi<T>(),
          ReciprocalPi<T>(),
          -ReciprocalPi<T>(),
          DegreeToRadian<T>(),
          -DegreeToRadian<T>(),

          RadianToDegree<T>(),
          -RadianToDegree<T>(),
          RadianToUniform<T>(),
          -RadianToUniform<T>(),
          Sin45<T>(),
          -Sin45<T>(),

          Epsilon<T>(),
          -Epsilon<T>(),
          SelfOcclusionEpsilon<T>(),
          -SelfOcclusionEpsilon<T>(),
          std::numeric_limits<T>::min(),
          -std::numeric_limits<T>::min(),
          std::numeric_limits<T>::epsilon(),
          -std::numeric_limits<T>::epsilon(),
      };
    }

    static constexpr ASizeT ImportantFloatConstantsSize = 39;

    template <typename T>
    static std::array<T, ImportantFloatConstantsSize> importantFloatConstants() {
      return {
          Zero<T>(),
          NegativeZero<T>(),
          Half<T>(),
          -Half<T>(),
          One<T>(),
          NegativeOne<T>(),
          OneHalf<T>(),
          -OneHalf<T>(),

          Two<T>(),
          NegativeTwo<T>(),
          Pi<T>(),
          -Pi<T>(),
          ReciprocalPi<T>(),
          -ReciprocalPi<T>(),
          DegreeToRadian<T>(),
          -DegreeToRadian<T>(),

          RadianToDegree<T>(),
          -RadianToDegree<T>(),
          RadianToUniform<T>(),
          -RadianToUniform<T>(),
          Sin45<T>(),
          -Sin45<T>(),
          Infinity<T>(),
          NegativeInfinity<T>(),

          Epsilon<T>(),
          -Epsilon<T>(),
          SelfOcclusionEpsilon<T>(),
          -SelfOcclusionEpsilon<T>(),
          std::numeric_limits<T>::max(),
          std::numeric_limits<T>::lowest(),
          std::numeric_limits<T>::min(),
          -std::numeric_limits<T>::min(),

          std::numeric_limits<T>::denorm_min(),
          -std::numeric_limits<T>::denorm_min(),
          std::numeric_limits<T>::epsilon(),
          -std::numeric_limits<T>::epsilon(),
          std::numeric_limits<T>::round_error(),
          -std::numeric_limits<T>::round_error(),
          NotANumber<T>()
      };
    }

    template <typename T, ASizeT Size>
    static std::array<T, Size> ofArrayType();

    template <>
    std::array<Float_32, VectorSizes::W> ofArrayType() {
      return {0.0f, 1.0f, 2.0f, Infinity<Float_32>()};
    }

    template <>
    std::array<Float_32, VectorSizes::X8> ofArrayType() {
      return {
          0.0f, 1.0f, 2.0f, Infinity<Float_32>(), -0.0f, -1.0f, -2.0f, NegativeInfinity<Float_32>(),
      };
    }

    template <>
    std::array<Float_64, VectorSizes::Y> ofArrayType() {
      return {2.0, Infinity<Float_64>()};
    }

    template <>
    std::array<Float_64, VectorSizes::W> ofArrayType() {
      return {
          0.0,
          1.0,
          2.0,
          Infinity<Float_64>(),
      };
    }

    template <typename T>
    static T ofVectorTypeFromArray(std::array<typename T::ValueType, T::SIZE> sampleComponents);

    template <>
    v_f32_4 ofVectorTypeFromArray(const std::array<v_f32_4::ValueType, v_f32_4::SIZE> sampleComponents) {
      return v_f32_4(
          sampleComponents.at(VectorIndices::X), sampleComponents.at(VectorIndices::Y),
          sampleComponents.at(VectorIndices::Z), sampleComponents.at(VectorIndices::W)
      );
    }

    template <typename T>
    static T ofVectorType();

    template <>
    v_f32_4 ofVectorType() {
      const auto sampleComponents = ofArrayType<v_f32_4::ValueType, v_f32_4::SIZE>();
      return ofVectorTypeFromArray<v_f32_4>(sampleComponents);
    }

    template <>
    v_f64_4 ofVectorTypeFromArray(const std::array<v_f64_4::ValueType, v_f64_4::SIZE> sampleComponents) {
      return v_f64_4(
          sampleComponents.at(VectorIndices::X), sampleComponents.at(VectorIndices::Y),
          sampleComponents.at(VectorIndices::Z), sampleComponents.at(VectorIndices::W)
      );
    }

    template <>
    v_f64_4 ofVectorType() {
      const auto sampleComponents = ofArrayType<v_f64_4::ValueType, v_f64_4::SIZE>();
      return ofVectorTypeFromArray<v_f64_4>(sampleComponents);
    }
  };
}
