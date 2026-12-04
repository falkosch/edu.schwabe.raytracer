#include "vectorization/v_f64_4/functions_trigonometry.h"

#include "vectorization/v_f64_4/accessors.h"
#include "vectorization/v_f64_4/blends.h"
#include "vectorization/v_f64_4/constants.h"
#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_f64_4/selects.h"

#include <cmath>

#include "vectorization/functions/exp.h"
#include "vectorization/functions/log.h"
#include "vectorization/functions/pow.h"

namespace vectorization {
  v_f64_4 log(const v_f64_4 &v) noexcept {
    return v_f64_4(std::log(x(v)), std::log(y(v)), std::log(z(v)), std::log(w(v)));
  }

  v_f64_4 exp(const v_f64_4 &v) noexcept {
    return v_f64_4(std::exp(x(v)), std::exp(y(v)), std::exp(z(v)), std::exp(w(v)));
  }

  v_f64_4 pow(const v_f64_4 &v, const v_f64_4 &exponent) noexcept {
    return v_f64_4(
        std::pow(x(v), x(exponent)), std::pow(y(v), y(exponent)),
        std::pow(z(v), z(exponent)), std::pow(w(v), w(exponent))
    );
  }

  v_f64_4 pow(const v_f64_4 &v, const v_f64_4::ValueType exponent) noexcept {
    return v_f64_4(
        std::pow(x(v), exponent), std::pow(y(v), exponent),
        std::pow(z(v), exponent), std::pow(w(v), exponent)
    );
  }

  v_f64_4 cbrt(const v_f64_4 &v) noexcept {
    // As v_f32_4's: a third of a positive float's bits, here of the upper 32 with the exponent, with the exponent's
    // bias put back, is within 5 % of its cube root. Three of Halley's steps on y^3 = x leave nothing of that error.
    const auto signBits = v & NegativeZero<v_f64_4>();
    const auto x = v ^ signBits;
    // 2^52: its sum with a smaller integer holds the integer in the lowest bits
    const v_f64_4 integers(4503599627370496.0);
    const auto upperBits = ((x >> Int_64{32}) | integers) - integers;
    const auto third = multiplyAdd(upperBits, v_f64_4(1.0 / 3.0), v_f64_4(715094163.0));
    auto y = (third + integers) << Int_64{32};
    for (auto step = 0; step < 3; ++step) {
      const auto cube = y * y * y;
      y = y + y * ((x - cube) / (cube + cube + x));
    }
    return select(x == Zero<v_f64_4>(), v, y | signBits);
  }

  v_f64_4 atan2(const v_f64_4 &x, const v_f64_4 &y) noexcept {
    const auto zero = Zero<v_f64_4>();
    const auto absX = abs(x);
    const auto absY = abs(y);
    // As v_f32_4's: the arc tangent of a ratio t in [0, 1], above 22.5 degrees by atan(t) = pi / 4 + atan((t - 1) /
    // (t + 1)), which leaves ratios within tan(pi / 8) for the rational approximation (Cephes' atan).
    const auto smaller = min(absX, absY);
    const auto larger = max(absX, absY);
    const auto beyondEighth = smaller > larger * v_f64_4(0.41421356237309503);
    const auto numerator = select(beyondEighth, smaller - larger, smaller);
    const auto denominator = select(beyondEighth, smaller + larger, larger);
    const auto t = select(denominator > zero, numerator / denominator, zero);
    const auto tt = t * t;
    auto p = multiplyAdd(v_f64_4(-8.750608600031904122785e-1), tt, v_f64_4(-1.615753718733365076637e1));
    p = multiplyAdd(p, tt, v_f64_4(-7.500855792314704667340e1));
    p = multiplyAdd(p, tt, v_f64_4(-1.228866684490136173410e2));
    p = multiplyAdd(p, tt, v_f64_4(-6.485021904942025371773e1));
    auto q = tt + v_f64_4(2.485846490142306297962e1);
    q = multiplyAdd(q, tt, v_f64_4(1.650270098316988542046e2));
    q = multiplyAdd(q, tt, v_f64_4(4.328810604912902668951e2));
    q = multiplyAdd(q, tt, v_f64_4(4.853903996359136964868e2));
    q = multiplyAdd(q, tt, v_f64_4(1.945506571482613964425e2));
    auto angle = multiplyAdd(tt * (p / q), t, t) + select(beyondEighth, v_f64_4(0.78539816339744831), zero);
    // back from the first octant: mirrored at 45 degrees, at the y axis and at the x axis
    angle = select(absY > absX, v_f64_4(1.5707963267948966) - angle, angle);
    angle = select(x < zero, v_f64_4(3.1415926535897932) - angle, angle);
    return select(y < zero, -angle, angle);
  }

  v_f64_4 sin(const v_f64_4 &v) noexcept {
    return v_f64_4(std::sin(x(v)), std::sin(y(v)), std::sin(z(v)), std::sin(w(v)));
  }

  v_f64_4 cos(const v_f64_4 &v) noexcept {
    return v_f64_4(std::cos(x(v)), std::cos(y(v)), std::cos(z(v)), std::cos(w(v)));
  }

  void sincos(const v_f64_4 &v, v_f64_4 &outSin, v_f64_4 &outCos) noexcept {
    outSin = v_f64_4(std::sin(x(v)), std::sin(y(v)), std::sin(z(v)), std::sin(w(v)));
    outCos = v_f64_4(std::cos(x(v)), std::cos(y(v)), std::cos(z(v)), std::cos(w(v)));
  }

  v_f64_4 log3(const v_f64_4 &v) noexcept {
    return blend<false, false, false, true>(log(v), v);
  }

  v_f64_4 exp3(const v_f64_4 &v) noexcept {
    return blend<false, false, false, true>(exp(v), v);
  }

  v_f64_4 pow3(const v_f64_4 &v, const v_f64_4 &exponent) noexcept {
    return blend<false, false, false, true>(pow(v, exponent), v);
  }

  v_f64_4 pow3(const v_f64_4 &v, const v_f64_4::ValueType exponent) noexcept {
    return blend<false, false, false, true>(pow(v, exponent), v);
  }

  v_f64_4 sin3(const v_f64_4 &v) noexcept {
    return blend<false, false, false, true>(sin(v), v);
  }

  v_f64_4 cos3(const v_f64_4 &v) noexcept {
    return blend<false, false, false, true>(cos(v), v);
  }
}
