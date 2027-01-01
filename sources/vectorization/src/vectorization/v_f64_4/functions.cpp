#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/functions_trigonometry.h"

#include "vectorization/v_f64_4/accessors.h"
#include "vectorization/v_f64_4/blends.h"
#include "vectorization/v_f64_4/constants.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_f64_4/swizzles.h"

#include "vectorization/v_i64_4/accessors.h"
#include "vectorization/v_i64_4/functions.h"

#include <cassert>

#include "vectorization/functions/abs.h"
#include "vectorization/functions/gather.h"
#include "vectorization/functions/acos.h"
#include "vectorization/functions/add_subtract.h"
#include "vectorization/functions/atan2.h"
#include "vectorization/functions/ceil.h"
#include "vectorization/functions/floor.h"
#include "vectorization/functions/fract.h"
#include "vectorization/functions/highest_lane.h"
#include "vectorization/functions/is_nan.h"
#include "vectorization/functions/max.h"
#include "vectorization/functions/min.h"
#include "vectorization/functions/mix.h"
#include "vectorization/functions/modulo.h"
#include "vectorization/functions/multiply_add.h"
#include "vectorization/functions/multiply_add_sub.h"
#include "vectorization/functions/multiply_sub.h"
#include "vectorization/functions/multiply_sub_add.h"
#include "vectorization/functions/negative_multiply_add.h"
#include "vectorization/functions/negative_multiply_sub.h"
#include "vectorization/functions/reciprocal.h"
#include "vectorization/functions/round.h"
#include "vectorization/functions/rsqrt.h"
#include "vectorization/functions/movemask.h"
#include "vectorization/functions/sqr.h"
#include "vectorization/functions/sqrt.h"

namespace vectorization
{
    v_f64_4 min(const v_f64_4& a, const v_f64_4& b) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return min(a.components, b.components);
#else
        return {{min(a.components.lo, b.components.lo), min(a.components.hi, b.components.hi)}};
#endif
    }

    v_f64_4 minv(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        // One result in every lane: lane by lane with the operands swapped, the lanes differed for NaN and zeros of
        // either sign
        const auto minHalves =
            _mm_min_pd(_mm256_castpd256_pd128(v.components), _mm256_extractf128_pd(v.components, 1));
        const auto swapped = _mm_shuffle_pd(minHalves, minHalves, 1);
        const auto scalar = _mm_min_pd(minHalves, swapped);
        const auto result = _mm_unpacklo_pd(scalar, scalar);
        return joinHalves(result, result);
#else
        const auto minHalves = _mm_min_pd(v.components.lo, v.components.hi);
        const auto swapped = _mm_shuffle_pd(minHalves, minHalves, 1);
        const auto scalar = _mm_min_pd(minHalves, swapped);
        const auto result = _mm_unpacklo_pd(scalar, scalar);
        return {{result, result}};
#endif
    }

    v_f64_4::ValueType min(const v_f64_4& v) noexcept
    {
        return x(minv(v));
    }

    v_f64_4 min3v(const v_f64_4& v) noexcept
    {
        return min(min(xxxx(v), yyyy(v)), zzzz(v));
    }

    v_f64_4::ValueType min3(const v_f64_4& v) noexcept
    {
        return x(min3v(v));
    }

    v_f64_4 max(const v_f64_4& a, const v_f64_4& b) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return max(a.components, b.components);
#else
        return {{max(a.components.lo, b.components.lo), max(a.components.hi, b.components.hi)}};
#endif
    }

    v_f64_4 maxv(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        // One result in every lane: lane by lane with the operands swapped, the lanes differed for NaN and zeros of
        // either sign
        const auto maxHalves =
            _mm_max_pd(_mm256_castpd256_pd128(v.components), _mm256_extractf128_pd(v.components, 1));
        const auto swapped = _mm_shuffle_pd(maxHalves, maxHalves, 1);
        const auto scalar = _mm_max_pd(maxHalves, swapped);
        const auto result = _mm_unpacklo_pd(scalar, scalar);
        return joinHalves(result, result);
#else
        const auto maxHalves = _mm_max_pd(v.components.lo, v.components.hi);
        const auto swapped = _mm_shuffle_pd(maxHalves, maxHalves, 1);
        const auto scalar = _mm_max_pd(maxHalves, swapped);
        const auto result = _mm_unpacklo_pd(scalar, scalar);
        return {{result, result}};
#endif
    }

    v_f64_4::ValueType max(const v_f64_4& v) noexcept
    {
        return x(maxv(v));
    }

    v_f64_4 max3v(const v_f64_4& v) noexcept
    {
        return max(max(xxxx(v), yyyy(v)), zzzz(v));
    }

    v_f64_4::ValueType max3(const v_f64_4& v) noexcept
    {
        return x(max3v(v));
    }

    // Sums as (p0 + p1) + (p2 + p3), the order of v_f32_4's horizontalSumv and dotv (_mm_dp_ps): v_f64_4 is Float4 in
    // high precision.
    v_f64_4 horizontalSumv(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        const auto pairSums = _mm256_add_pd(v.components, _mm256_permute_pd(v.components, 0x05));
        return _mm256_add_pd(pairSums, zwxy(pairSums));
#else
        const auto lo = _mm_add_pd(v.components.lo, _mm_shuffle_pd(v.components.lo, v.components.lo, 1));
        const auto hi = _mm_add_pd(v.components.hi, _mm_shuffle_pd(v.components.hi, v.components.hi, 1));
        const auto result = _mm_add_pd(lo, hi);
        return {{result, result}};
#endif
    }

    v_f64_4::ValueType horizontalSum(const v_f64_4& v) noexcept
    {
        return x(horizontalSumv(v));
    }

    // Sums as (p0 + p1) + p2, the order of v_f32_4's horizontalSum3v and dot3v (_mm_dp_ps)
    v_f64_4 horizontalSum3v(const v_f64_4& v) noexcept
    {
        return xxxx(v) + yyyy(v) + zzzz(v);
    }

    v_f64_4::ValueType horizontalSum3(const v_f64_4& v) noexcept
    {
        return x(horizontalSum3v(v));
    }

    v_f64_4 dotv(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return horizontalSumv(a * b);
    }

    v_f64_4::ValueType dot(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return x(dotv(a, b));
    }

    v_f64_4 dot3v(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return horizontalSum3v(a * b);
    }

    v_f64_4::ValueType dot3(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return x(dot3v(a, b));
    }

    v_f64_4 lengthv(const v_f64_4& v) noexcept
    {
        return sqrt(dotv(v, v));
    }

    v_f64_4::ValueType length(const v_f64_4& v) noexcept
    {
        return x(lengthv(v));
    }

    v_f64_4 rlengthv(const v_f64_4& v) noexcept
    {
        return rsqrt(dotv(v, v));
    }

    v_f64_4::ValueType rlength(const v_f64_4& v) noexcept
    {
        return x(rlengthv(v));
    }

    v_f64_4 length3v(const v_f64_4& v) noexcept
    {
        return sqrt(dot3v(v, v));
    }

    v_f64_4::ValueType length3(const v_f64_4& v) noexcept
    {
        return x(length3v(v));
    }

    v_f64_4 rlength3v(const v_f64_4& v) noexcept
    {
        return rsqrt(dot3v(v, v));
    }

    v_f64_4::ValueType rlength3(const v_f64_4& v) noexcept
    {
        return x(rlength3v(v));
    }

    v_f64_4 normalize(const v_f64_4& v) noexcept
    {
        assert(dot(v, v) > Zero<v_f64_4::ValueType>() && "normalize of zero-length vector");
#ifdef VECTORIZATION_APPROXIMATIONS
        return v * rlengthv(v);
#else
        return v / lengthv(v);
#endif
    }

    v_f64_4 normalize3(const v_f64_4& v) noexcept
    {
        assert(dot3(v, v) > Zero<v_f64_4::ValueType>() && "normalize3 of zero-length vector");
#ifdef VECTORIZATION_APPROXIMATIONS
        return zeroW(v * rlength3v(v));
#else
        return zeroW(v / length3v(v));
#endif
    }

    v_f64_4 distancev(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return lengthv(a - b);
    }

    v_f64_4::ValueType distance(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return x(distancev(a, b));
    }

    v_f64_4 distance3v(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return length3v(b - a);
    }

    v_f64_4::ValueType distance3(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return x(distance3v(a, b));
    }

    v_f64_4 reflect(const v_f64_4& incident, const v_f64_4& normal) noexcept
    {
        return reflect(incident, normal, dotv(normal, incident));
    }

    v_f64_4 reflect(const v_f64_4& incident, const v_f64_4& normal, const v_f64_4& NdotI) noexcept
    {
        return negativeMultiplyAdd(normal, NdotI + NdotI, incident);
    }

    v_f64_4
    refractEta(const v_f64_4& incident, const v_f64_4& normal, const v_f64_4& NdotI, const v_f64_4& eta) noexcept
    {
        // By Snell's law: https://en.wikipedia.org/wiki/Snell%27s_law#Vector_form
        const v_f64_4 etaNdotI = eta * NdotI;
        const v_f64_4 sinSqrPhiT = multiplySub(eta, eta, etaNdotI * etaNdotI);
        const v_f64_4 cosSqrPhiT = One<v_f64_4>() - sinSqrPhiT;

        if (isNegative(cosSqrPhiT))
        {
            // Total internal reflection
            return Zero<v_f64_4>();
        }

        return multiplySub(eta, incident, (etaNdotI + sqrt(cosSqrPhiT)) * normal);
    }

    v_f64_4 refractEta(const v_f64_4& incident, const v_f64_4& normal, const v_f64_4& eta) noexcept
    {
        return refractEta(incident, normal, dotv(normal, incident), eta);
    }

    v_f64_4 refract(const v_f64_4& incident, const v_f64_4& normal, const v_f64_4& eta) noexcept
    {
        return refract(incident, normal, dotv(normal, incident), eta);
    }

    v_f64_4 refract(const v_f64_4& incident, const v_f64_4& normal, const v_f64_4& NdotI, const v_f64_4& eta) noexcept
    {
        if (isNegative(NdotI))
        {
            return refractEta(incident, normal, NdotI, xxxx(eta));
        }
        return refractEta(incident, -normal, -NdotI, yyyy(eta));
    }

    v_f64_4 refract(
        const v_f64_4::VectorBoolType& cullingOrientation, const v_f64_4& incident, const v_f64_4& normal,
        const v_f64_4& eta
    ) noexcept
    {
        return refract(cullingOrientation, incident, normal, dotv(normal, incident), eta);
    }

    v_f64_4 refract(
        const v_f64_4::VectorBoolType& cullingOrientation, const v_f64_4& incident, const v_f64_4& normal,
        const v_f64_4& NdotI, const v_f64_4& eta
    ) noexcept
    {
        if (x(cullingOrientation)) // => NdotI < 0
        {
            return refractEta(incident, normal, NdotI, xxxx(eta));
        }
        if (y(cullingOrientation)) // => NdotI > 0
        {
            return refractEta(incident, -normal, -NdotI, yyyy(eta));
        }
        // cullingOrientation is zero => "no culling" set => no implicit ray-orientation set
        return refract(incident, normal, NdotI, eta);
    }

    v_f64_4 mix(const v_f64_4& a, const v_f64_4& b, const v_f64_4& factor) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return mix(a.components, b.components, factor.components);
#else
        return {
            {
                mix(a.components.lo, b.components.lo, factor.components.lo),
                mix(a.components.hi, b.components.hi, factor.components.hi)
            }
        };
#endif
    }

    v_f64_4 mix(const v_f64_4& a, const v_f64_4& b, const v_f64_4::ValueType factor) noexcept
    {
        return mix(a, b, v_f64_4(factor));
    }

    v_f64_4 multiplyAdd(const v_f64_4& a, const v_f64_4& b, const v_f64_4& c) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return multiplyAdd(a.components, b.components, c.components);
#else
        return {
            {
                multiplyAdd(a.components.lo, b.components.lo, c.components.lo),
                multiplyAdd(a.components.hi, b.components.hi, c.components.hi)
            }
        };
#endif
    }

    v_f64_4 multiplySub(const v_f64_4& a, const v_f64_4& b, const v_f64_4& c) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return multiplySub(a.components, b.components, c.components);
#else
        return {
            {
                multiplySub(a.components.lo, b.components.lo, c.components.lo),
                multiplySub(a.components.hi, b.components.hi, c.components.hi)
            }
        };
#endif
    }

    v_f64_4 multiplyAddSub(const v_f64_4& a, const v_f64_4& b, const v_f64_4& c) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return multiplyAddSub(a.components, b.components, c.components);
#else
        return {
            {
                multiplyAddSub(a.components.lo, b.components.lo, c.components.lo),
                multiplyAddSub(a.components.hi, b.components.hi, c.components.hi)
            }
        };
#endif
    }

    v_f64_4 multiplySubAdd(const v_f64_4& a, const v_f64_4& b, const v_f64_4& c) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return multiplySubAdd(a.components, b.components, c.components);
#else
        return {
            {
                multiplySubAdd(a.components.lo, b.components.lo, c.components.lo),
                multiplySubAdd(a.components.hi, b.components.hi, c.components.hi)
            }
        };
#endif
    }

    v_f64_4 negativeMultiplyAdd(const v_f64_4& a, const v_f64_4& b, const v_f64_4& c) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return negativeMultiplyAdd(a.components, b.components, c.components);
#else
        return {
            {
                negativeMultiplyAdd(a.components.lo, b.components.lo, c.components.lo),
                negativeMultiplyAdd(a.components.hi, b.components.hi, c.components.hi)
            }
        };
#endif
    }

    v_f64_4 negativeMultiplySub(const v_f64_4& a, const v_f64_4& b, const v_f64_4& c) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return negativeMultiplySub(a.components, b.components, c.components);
#else
        return {
            {
                negativeMultiplySub(a.components.lo, b.components.lo, c.components.lo),
                negativeMultiplySub(a.components.hi, b.components.hi, c.components.hi)
            }
        };
#endif
    }

    v_f64_4 zeroW(const v_f64_4& v) noexcept
    {
        return blend<false, false, false, true>(v, Zero<v_f64_4>());
    }

    v_f64_4 oneW(const v_f64_4& v) noexcept
    {
        return blend<false, false, false, true>(v, One<v_f64_4>());
    }

    v_f64_4::BoolType isNegative(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return movemask(v.components);
#else
        return movemask(v.components.lo)
            | (movemask(v.components.hi) << 2);
#endif
    }

    v_f64_4::VectorBoolType isNaN(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return _mm256_castpd_si256(isNaN(v.components));
#else
        return {{_mm_castpd_si128(isNaN(v.components.lo)), _mm_castpd_si128(isNaN(v.components.hi))}};
#endif
    }

    v_f64_4::VectorBoolType isNaN(const v_f64_4& a, const v_f64_4& b) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return _mm256_castpd_si256(isNaN(a.components, b.components));
#else
        return {
            {
                _mm_castpd_si128(isNaN(a.components.lo, b.components.lo)),
                _mm_castpd_si128(isNaN(a.components.hi, b.components.hi))
            }
        };
#endif
    }

    v_f64_4 addSubtract(const v_f64_4& a, const v_f64_4& b) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return addSubtract(a.components, b.components);
#else
        return {
            {
                addSubtract(a.components.lo, b.components.lo),
                addSubtract(a.components.hi, b.components.hi)
            }
        };
#endif
    }

    v_f64_4 sqrt(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return sqrt(v.components);
#else
        return {{sqrt(v.components.lo), sqrt(v.components.hi)}};
#endif
    }

    v_f64_4 sqr(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return sqr(v.components);
#else
        return {{sqr(v.components.lo), sqr(v.components.hi)}};
#endif
    }

    v_f64_4 reciprocal(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return reciprocal(v.components);
#else
        return {{reciprocal(v.components.lo), reciprocal(v.components.hi)}};
#endif
    }

    v_f64_4 rsqrt(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return rsqrt(v.components);
#else
        return {{rsqrt(v.components.lo), rsqrt(v.components.hi)}};
#endif
    }

    v_f64_4 ceil(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return ceil(v.components);
#else
        return {{ceil(v.components.lo), ceil(v.components.hi)}};
#endif
    }

    v_f64_4 floor(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return floor(v.components);
#else
        return {{floor(v.components.lo), floor(v.components.hi)}};
#endif
    }

    v_f64_4 round(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return round(v.components);
#else
        return {{round(v.components.lo), round(v.components.hi)}};
#endif
    }

    v_f64_4 fract(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return fract(v.components);
#else
        return {{fract(v.components.lo), fract(v.components.hi)}};
#endif
    }

    v_f64_4 modulo(const v_f64_4& a, const v_f64_4& b) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return modulo(a.components, b.components);
#else
        return {{modulo(a.components.lo, b.components.lo), modulo(a.components.hi, b.components.hi)}};
#endif
    }

    v_f64_4 abs(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return abs(v.components);
#else
        return {{abs(v.components.lo), abs(v.components.hi)}};
#endif
    }

    v_f64_4 clamp(const v_f64_4& v, const v_f64_4& lower, const v_f64_4& upper) noexcept
    {
        return max(lower, min(v, upper));
    }

    v_f64_4 cross3(const v_f64_4& a, const v_f64_4& b) noexcept
    {
        return multiplySub(yzxw(a), zxyw(b), zxyw(a) * yzxw(b));
    }

    v_f64_4 mapOrthogonal(const v_f64_4& v, const v_f64_4& sPlane, const v_f64_4& tPlane) noexcept
    {
        // {v . sPlane, v . tPlane, 0, 1}
        const v_f64_4 st = blend<false, true, false, false>(dotv(v, sPlane), dotv(v, tPlane));
        return blend<false, false, true, true>(st, oneW(Zero<v_f64_4>()));
    }

    v_f64_4 mapSpherical(const v_f64_4& v) noexcept
    {
        // The azimuth and the polar angle in two lanes of one atan2: acos(c) is the angle of the point (c, sqrt(1 -
        // c^2)), here of (-y, sqrt(1 - y^2)) beside (z, x). The other lanes take the angle of (1, 0), which is 0.
        // (std's acos and atan2 one after the other: 31 ns against 14 ns, measured for the sphere lights' irradiance)
        using VT = v_f64_4::ValueType;
        const auto one = One<v_f64_4>();
        const auto sines = sqrt(max(one - v * v, Zero<v_f64_4>()));
        const auto firsts = blend<false, false, true, true>(
            swizzle<2, 1, 2, 3>(v) * v_f64_4(One<VT>(), NegativeOne<VT>(), One<VT>(), One<VT>()), one
        );
        const auto seconds =
            blend<false, false, true, true>(blend<false, true, false, false>(xxxx(v), sines), Zero<v_f64_4>());
        return atan2(firsts, seconds) * v_f64_4(RadianToUniform<VT>(), ReciprocalPi<VT>(), Zero<VT>(), Zero<VT>())
            + v_f64_4(Half<VT>(), Zero<VT>(), Zero<VT>(), One<VT>());
    }

    ASizeT argmin(const v_f64_4& v) noexcept
    {
        return highestLane(static_cast<Int_32>(isNegative(v == minv(v))));
    }

    ASizeT argmax(const v_f64_4& v) noexcept
    {
        return highestLane(static_cast<Int_32>(isNegative(v == maxv(v))));
    }

    ASizeT argmin3(const v_f64_4& v) noexcept
    {
        return highestLane(static_cast<Int_32>(isNegative(zeroW(v == min3v(v)))));
    }

    ASizeT argmax3(const v_f64_4& v) noexcept
    {
        return highestLane(static_cast<Int_32>(isNegative(zeroW(v == max3v(v)))));
    }

    v_f64_4 axisAlignedNormal3(const v_f64_4& normal) noexcept
    {
        const auto normalSigns = One<v_f64_4>() | (normal & NegativeZero<v_f64_4>());
        return replaceComponent(Zero<v_f64_4>(), normalSigns, argmax3(abs(normal)));
    }

    bool anyTrue(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return movemask(v.components) != 0;
#else
        return movemask(v.components.lo) != 0
            || movemask(v.components.hi) != 0;
#endif
    }

    bool anyFalse(const v_f64_4& v) noexcept
    {
        return !allTrue(v);
    }

    bool allTrue(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return movemask(v.components) == 0xF;
#else
        return movemask(v.components.lo) == 0x3
            && movemask(v.components.hi) == 0x3;
#endif
    }

    bool allFalse(const v_f64_4& v) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return movemask(v.components) == 0;
#else
        return movemask(v.components.lo) == 0
            && movemask(v.components.hi) == 0;
#endif
    }

    bool anyTrue3(const v_f64_4& v) noexcept
    {
        return (isNegative(v) & 0x7) != 0;
    }

    bool anyFalse3(const v_f64_4& v) noexcept
    {
        return !allTrue3(v);
    }

    bool allTrue3(const v_f64_4& v) noexcept
    {
        return (isNegative(v) & 0x7) == 0x7;
    }

    bool allFalse3(const v_f64_4& v) noexcept
    {
        return (isNegative(v) & 0x7) == 0;
    }

    v_f64_4 gather(const v_f64_4::ValueType* values, const v_i64_4& indices) noexcept
    {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
        return gather(values, indices.components);
#else
        return {{gather(values, indices.components.lo), gather(values, indices.components.hi)}};
#endif
    }
}
