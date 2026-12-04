#include "vectorization/v_f32_8/functions_trigonometry.h"

#include "vectorization/v_f32_8/accessors.h"
#include "vectorization/v_f32_8/constants.h"
#include "vectorization/v_f32_8/functions.h"
#include "vectorization/v_f32_8/operators.h"
#include "vectorization/v_f32_8/selects.h"

#include "vectorization/functions/cos.h"
#include "vectorization/functions/exp.h"
#include "vectorization/functions/log.h"
#include "vectorization/functions/sin.h"

#define USE_THIRD_PARTY 1

#if defined(USE_THIRD_PARTY)

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include <avx_mathfun.h>
#else
#define USE_SSE2 1
#include <sse_mathfun.h>
#undef USE_SSE2
#endif

#endif

namespace vectorization {
  v_f32_8 log(const v_f32_8 &v) noexcept {
#ifdef USE_THIRD_PARTY
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return log256_ps(v.components);
#else
    return {{log_ps(v.components.lo), log_ps(v.components.hi)}};
#endif
#else
    return v_f32_8(log(x1(v)), log(x2(v)), log(x3(v)), log(x4(v)),
                   log(x5(v)), log(x6(v)), log(x7(v)), log(x8(v)));
#endif
  }

  v_f32_8 exp(const v_f32_8 &v) noexcept {
#ifdef USE_THIRD_PARTY
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return exp256_ps(v.components);
#else
    return {{exp_ps(v.components.lo), exp_ps(v.components.hi)}};
#endif
#else
    return v_f32_8(exp(x1(v)), exp(x2(v)), exp(x3(v)), exp(x4(v)),
                   exp(x5(v)), exp(x6(v)), exp(x7(v)), exp(x8(v)));
#endif
  }

  v_f32_8 pow(const v_f32_8 &v, const v_f32_8 &exponent) noexcept {
    // exp(exponent * log(v)), lane-wise. The logarithm has no value at 0: there the power is 0 for a positive
    // exponent, 1 for the exponent 0 and infinite for a negative one. A negative base gives NaN, whatever the exponent.
    const auto zero = Zero<v_f32_8>();
    const auto atZero =
        select(exponent > zero, zero, select(exponent < zero, Infinity<v_f32_8>(), One<v_f32_8>()));
    return select(v > zero, exp(exponent * log(v)), select(v == zero, atZero, NotANumber<v_f32_8>()));
  }

  v_f32_8 pow(const v_f32_8 &v, const v_f32_8::ValueType exponent) noexcept {
    return pow(v, v_f32_8(exponent));
  }

  v_f32_8 cbrt(const v_f32_8 &v) noexcept {
    // as v_f32_4's: a third of the bits of a positive float is within 4 % of its cube root, then two of Halley's steps
    const auto signBits = v & NegativeZero<v_f32_8>();
    const auto x = v ^ signBits;
    const v_f32_8 thirdOf(1.0f / 3.0f);
    const v_f32_8 bias(709921696.0f);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    const auto bits = _mm256_cvtepi32_ps(_mm256_castps_si256(x.components));
    const auto third = multiplyAdd(v_f32_8(bits), thirdOf, bias);
    auto y = v_f32_8(_mm256_castsi256_ps(_mm256_cvtps_epi32(third.components)));
#else
    const auto floatOfBits = [](const __m128 half) { return _mm_cvtepi32_ps(_mm_castps_si128(half)); };
    const auto bitsOfFloat = [](const __m128 half) { return _mm_castsi128_ps(_mm_cvtps_epi32(half)); };
    const v_f32_8 bits(v_f32_8::PackedType{floatOfBits(x.components.lo), floatOfBits(x.components.hi)});
    const auto third = multiplyAdd(bits, thirdOf, bias);
    v_f32_8 y(v_f32_8::PackedType{bitsOfFloat(third.components.lo), bitsOfFloat(third.components.hi)});
#endif
    for (auto step = 0; step < 2; ++step) {
      const auto cube = y * y * y;
      y = y + y * ((x - cube) / (cube + cube + x));
    }
    return select(x == Zero<v_f32_8>(), v, y | signBits);
  }

  v_f32_8 atan2(const v_f32_8 &x, const v_f32_8 &y) noexcept {
    const auto zero = Zero<v_f32_8>();
    const auto absX = abs(x);
    const auto absY = abs(y);
    // the angle of (larger, smaller) lies within 45 degrees: the arc tangent of a ratio t in [0, 1]. Above 22.5
    // degrees, atan(t) = pi / 4 + atan((t - 1) / (t + 1)), which leaves ratios within tan(pi / 8) for the polynomial
    // (Cephes' atanf) and takes one division for either case.
    const auto smaller = min(absX, absY);
    const auto larger = max(absX, absY);
    const auto beyondEighth = smaller > larger * v_f32_8(0.4142135623730950f);
    const auto numerator = select(beyondEighth, smaller - larger, smaller);
    const auto denominator = select(beyondEighth, smaller + larger, larger);
    const auto t = select(denominator > zero, numerator / denominator, zero);
    const auto tt = t * t;
    auto polynomial = multiplyAdd(v_f32_8(8.05374449538e-2f), tt, v_f32_8(-1.38776856032e-1f));
    polynomial = multiplyAdd(polynomial, tt, v_f32_8(1.99777106478e-1f));
    polynomial = multiplyAdd(polynomial, tt, v_f32_8(-3.33329491539e-1f));
    auto angle = multiplyAdd(polynomial * tt, t, t) + select(beyondEighth, v_f32_8(0.7853981633974483f), zero);
    // back from the first octant: mirrored at 45 degrees, at the y-axis and at the x-axis
    angle = select(absY > absX, v_f32_8(1.5707963267948966f) - angle, angle);
    angle = select(x < zero, v_f32_8(3.1415926535897932f) - angle, angle);
    return select(y < zero, -angle, angle);
  }

  v_f32_8 sin(const v_f32_8 &v) noexcept {
#ifdef USE_THIRD_PARTY
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return sin256_ps(v.components);
#else
    return {{sin_ps(v.components.lo), sin_ps(v.components.hi)}};
#endif
#else
    return v_f32_8(sin(x1(v)), sin(x2(v)), sin(x3(v)), sin(x4(v)),
                   sin(x5(v)), sin(x6(v)), sin(x7(v)), sin(x8(v)));
#endif
  }

  v_f32_8 cos(const v_f32_8 &v) noexcept {
#ifdef USE_THIRD_PARTY
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return cos256_ps(v.components);
#else
    return {{cos_ps(v.components.lo), cos_ps(v.components.hi)}};
#endif
#else
    return v_f32_8(cos(x1(v)), cos(x2(v)), cos(x3(v)), cos(x4(v)),
                   cos(x5(v)), cos(x6(v)), cos(x7(v)), cos(x8(v)));
#endif
  }

  void sincos(const v_f32_8 &v, v_f32_8 &outSin, v_f32_8 &outCos) noexcept {
#ifdef USE_THIRD_PARTY
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    v8sf s;
    v8sf c;
    sincos256_ps(v.components, &s, &c);
    outSin = s;
    outCos = c;
#else
    v4sf slo, shi, clo, chi;
    sincos_ps(v.components.lo, &slo, &clo);
    sincos_ps(v.components.hi, &shi, &chi);
    outSin = {{slo, shi}};
    outCos = {{clo, chi}};
#endif
#else
    outSin = v_f32_8(sin(x1(v)), sin(x2(v)), sin(x3(v)), sin(x4(v)),
                     sin(x5(v)), sin(x6(v)), sin(x7(v)), sin(x8(v)));
    outCos = v_f32_8(cos(x1(v)), cos(x2(v)), cos(x3(v)), cos(x4(v)),
                     cos(x5(v)), cos(x6(v)), cos(x7(v)), cos(x8(v)));
#endif
  }
}
