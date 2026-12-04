#include "vectorization/v_f32_4/functions_trigonometry.h"

#include "vectorization/v_f32_4/accessors.h"
#include "vectorization/v_f32_4/blends.h"
#include "vectorization/v_f32_4/constants.h"
#include "vectorization/v_f32_4/functions.h"
#include "vectorization/v_f32_4/operators.h"
#include "vectorization/v_f32_4/selects.h"

#include "vectorization/functions/cos.h"
#include "vectorization/functions/exp.h"
#include "vectorization/functions/log.h"
#include "vectorization/functions/sin.h"

#define USE_THIRD_PARTY 1

#if defined(USE_THIRD_PARTY)

#define USE_SSE2 1
#include <sse_mathfun.h>
#undef USE_SSE2

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
// #include <avx_mathfun.h>
#endif

#endif

namespace vectorization {
  v_f32_4 log(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return log_ps(v.components);

#else

    return v_f32_4(log(x(v)), log(y(v)), log(z(v)), log(w(v)));

#endif
  }

  v_f32_4 log3(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return blend<false, false, false, true>(log_ps(v.components), v.components);

#else

    return v_f32_4(log(x(v)), log(y(v)), log(z(v)), w(v));

#endif
  }

  v_f32_4 exp(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return exp_ps(v.components);

#else

    return v_f32_4(exp(x(v)), exp(y(v)), exp(z(v)), exp(w(v)));

#endif
  }

  v_f32_4 exp3(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return blend<false, false, false, true>(exp_ps(v.components), v.components);

#else

    return v_f32_4(exp(x(v)), exp(y(v)), exp(z(v)), w(v));

#endif
  }

  v_f32_4 pow(const v_f32_4 &v, const v_f32_4 &exponent) noexcept {
    // exp(exponent * log(v)), lane-wise. The logarithm has no value at 0: there the power is 0 for a positive
    // exponent, 1 for the exponent 0 and infinite for a negative one. A negative base gives NaN, whatever the exponent.
    const auto zero = Zero<v_f32_4>();
    const auto atZero =
        select(exponent > zero, zero, select(exponent < zero, Infinity<v_f32_4>(), One<v_f32_4>()));
    return select(v > zero, exp(exponent * log(v)), select(v == zero, atZero, NotANumber<v_f32_4>()));
  }

  v_f32_4 pow(const v_f32_4 &v, const v_f32_4::ValueType exponent) noexcept {
    return pow(v, v_f32_4(exponent));
  }

  v_f32_4 pow3(const v_f32_4 &v, const v_f32_4 &exponent) noexcept {
    return blend<false, false, false, true>(pow(v, exponent), v);
  }

  v_f32_4 pow3(const v_f32_4 &v, const v_f32_4::ValueType exponent) noexcept {
    return blend<false, false, false, true>(pow(v, v_f32_4(exponent)), v);
  }

  v_f32_4 cbrt(const v_f32_4 &v) noexcept {
    // A third of the bits of a positive float (a logarithm in steps of 2^-23, straight within each binade), with the
    // exponent's bias put back, is within 4 % of its cube root. Each of Halley's steps on y^3 = x leaves two thirds of
    // the cube of the error.
    const auto signBits = v & NegativeZero<v_f32_4>();
    const auto x = v ^ signBits;
    const auto bits = _mm_cvtepi32_ps(_mm_castps_si128(x.components));
    const auto third = multiplyAdd(v_f32_4(bits), v_f32_4(1.0f / 3.0f), v_f32_4(709921696.0f));
    auto y = v_f32_4(_mm_castsi128_ps(_mm_cvtps_epi32(third.components)));
    for (auto step = 0; step < 2; ++step) {
      const auto cube = y * y * y;
      y = y + y * ((x - cube) / (cube + cube + x));
    }
    return select(x == Zero<v_f32_4>(), v, y | signBits);
  }

  v_f32_4 atan2(const v_f32_4 &x, const v_f32_4 &y) noexcept {
    const auto zero = Zero<v_f32_4>();
    const auto absX = abs(x);
    const auto absY = abs(y);
    // the angle of (larger, smaller) lies within 45 degrees: the arc tangent of a ratio t in [0, 1]. Above 22.5
    // degrees, atan(t) = pi / 4 + atan((t - 1) / (t + 1)), which leaves ratios within tan(pi / 8) for the polynomial
    // (Cephes' atanf) and takes one division for either case.
    const auto smaller = min(absX, absY);
    const auto larger = max(absX, absY);
    const auto beyondEighth = smaller > larger * v_f32_4(0.4142135623730950f);
    const auto numerator = select(beyondEighth, smaller - larger, smaller);
    const auto denominator = select(beyondEighth, smaller + larger, larger);
    const auto t = select(denominator > zero, numerator / denominator, zero);
    const auto tt = t * t;
    auto polynomial = multiplyAdd(v_f32_4(8.05374449538e-2f), tt, v_f32_4(-1.38776856032e-1f));
    polynomial = multiplyAdd(polynomial, tt, v_f32_4(1.99777106478e-1f));
    polynomial = multiplyAdd(polynomial, tt, v_f32_4(-3.33329491539e-1f));
    auto angle = multiplyAdd(polynomial * tt, t, t) + select(beyondEighth, v_f32_4(0.7853981633974483f), zero);
    // back from the first octant: mirrored at 45 degrees, at the y-axis and at the x-axis
    angle = select(absY > absX, v_f32_4(1.5707963267948966f) - angle, angle);
    angle = select(x < zero, v_f32_4(3.1415926535897932f) - angle, angle);
    return select(y < zero, -angle, angle);
  }

  v_f32_4 sin(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return sin_ps(v.components);

#else

    return v_f32_4(sin(x(v)), sin(y(v)), sin(z(v)), sin(w(v)));

#endif
  }

  v_f32_4 sin3(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return blend<false, false, false, true>(sin_ps(v.components), v.components);

#else

    return v_f32_4(sin(x(v)), sin(y(v)), sin(z(v)), w(v));

#endif
  }

  v_f32_4 cos(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return cos_ps(v.components);

#else

    return v_f32_4(cos(x(v)), cos(y(v)), cos(z(v)), cos(w(v)));

#endif
  }

  v_f32_4 cos3(const v_f32_4 &v) noexcept {
#ifdef USE_THIRD_PARTY

    return blend<false, false, false, true>(cos_ps(v.components), v.components);

#else

    return v_f32_4(cos(x(v)), cos(y(v)), cos(z(v)), w(v));

#endif
  }

  void sincos(const v_f32_4 &v, v_f32_4 &outSin, v_f32_4 &outCos) noexcept {
#ifdef USE_THIRD_PARTY

    v4sf s;
    v4sf c;
    sincos_ps(v.components, &s, &c);
    outSin = s;
    outCos = c;

#else

    outSin = v_f32_4(sin(x(v)), sin(y(v)), sin(z(v)), sin(w(v)));
    outCos = v_f32_4(cos(x(v)), cos(y(v)), cos(z(v)), cos(w(v)));

#endif
  }
}
