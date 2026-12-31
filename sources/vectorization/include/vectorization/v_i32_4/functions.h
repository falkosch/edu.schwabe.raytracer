#pragma once

#include "type.h"

namespace vectorization
{
    v_i32_4 zeroW(const v_i32_4& v) noexcept;
    v_i32_4 oneW(const v_i32_4& v) noexcept;

    // returns ((~a) & b)
    v_i32_4 andnot(const v_i32_4& a, const v_i32_4& b) noexcept;

    // Returns a bitmask of VectorBits indicating components with negative values, one bit per component. A set bit
    // indicates a value less than "0".
    [[nodiscard]] v_i32_4::BoolType isNegative(const v_i32_4& v) noexcept;

    v_i32_4 abs(const v_i32_4& v) noexcept;

    v_i32_4 sqr(const v_i32_4& v) noexcept;

    // Integer lengths and distances are Manhattan lengths: the sum of the absolute component values.
    v_i32_4 lengthv(const v_i32_4& v) noexcept;
    v_i32_4 length3v(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType length(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType length3(const v_i32_4& v) noexcept;

    v_i32_4 distancev(const v_i32_4& a, const v_i32_4& b) noexcept;
    v_i32_4 distance3v(const v_i32_4& a, const v_i32_4& b) noexcept;
    [[nodiscard]] v_i32_4::ValueType distance(const v_i32_4& a, const v_i32_4& b) noexcept;
    [[nodiscard]] v_i32_4::ValueType distance3(const v_i32_4& a, const v_i32_4& b) noexcept;

    v_i32_4 min(const v_i32_4& a, const v_i32_4& b) noexcept;
    v_i32_4 minv(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType min(const v_i32_4& v) noexcept;
    v_i32_4 min3v(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType min3(const v_i32_4& v) noexcept;

    v_i32_4 max(const v_i32_4& a, const v_i32_4& b) noexcept;
    v_i32_4 maxv(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType max(const v_i32_4& v) noexcept;
    v_i32_4 max3v(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType max3(const v_i32_4& v) noexcept;

    v_i32_4 horizontalSumv(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType horizontalSum(const v_i32_4& v) noexcept;
    v_i32_4 horizontalSum3v(const v_i32_4& v) noexcept;
    [[nodiscard]] v_i32_4::ValueType horizontalSum3(const v_i32_4& v) noexcept;

    v_i32_4 dotv(const v_i32_4& a, const v_i32_4& b) noexcept;
    [[nodiscard]] v_i32_4::ValueType dot(const v_i32_4& a, const v_i32_4& b) noexcept;
    v_i32_4 dot3v(const v_i32_4& a, const v_i32_4& b) noexcept;
    [[nodiscard]] v_i32_4::ValueType dot3(const v_i32_4& a, const v_i32_4& b) noexcept;

    // The multiply-add family wraps around on overflow like the integer operators.
    // a * b + c
    v_i32_4 multiplyAdd(const v_i32_4& a, const v_i32_4& b, const v_i32_4& c) noexcept;
    // a * b - c
    v_i32_4 multiplySub(const v_i32_4& a, const v_i32_4& b, const v_i32_4& c) noexcept;
    // a * b with alternating sub/add of c: {a.x*b.x-c.x, a.y*b.y+c.y, a.z*b.z-c.z, a.w*b.w+c.w}
    v_i32_4 multiplyAddSub(const v_i32_4& a, const v_i32_4& b, const v_i32_4& c) noexcept;
    // a * b with alternating add/sub of c: {a.x*b.x+c.x, a.y*b.y-c.y, a.z*b.z+c.z, a.w*b.w-c.w}
    v_i32_4 multiplySubAdd(const v_i32_4& a, const v_i32_4& b, const v_i32_4& c) noexcept;
    // -(a * b) + c
    v_i32_4 negativeMultiplyAdd(const v_i32_4& a, const v_i32_4& b, const v_i32_4& c) noexcept;
    // -(a * b) - c
    v_i32_4 negativeMultiplySub(const v_i32_4& a, const v_i32_4& b, const v_i32_4& c) noexcept;

    // Alternately subtracts and adds: {a.x - b.x, a.y + b.y, a.z - b.z, a.w + b.w}
    v_i32_4 addSubtract(const v_i32_4& a, const v_i32_4& b) noexcept;

    // Remainder of the truncating division per component, like operator%: the result has the sign of a.
    v_i32_4 modulo(const v_i32_4& a, const v_i32_4& b) noexcept;

    v_i32_4 clamp(const v_i32_4& v, const v_i32_4& lower, const v_i32_4& upper) noexcept;

    // Index of the smallest/largest component; of several equal ones, the highest index.
    [[nodiscard]] ASizeT argmin(const v_i32_4& v) noexcept;
    [[nodiscard]] ASizeT argmax(const v_i32_4& v) noexcept;
    [[nodiscard]] ASizeT argmin3(const v_i32_4& v) noexcept;
    [[nodiscard]] ASizeT argmax3(const v_i32_4& v) noexcept;

    // The tests are bitwise: allTrue needs all bits of the tested components set, anyTrue any bit, allFalse none and
    // anyFalse not all. Comparison masks set all or none of a component's bits.
    [[nodiscard]] bool anyTrue(const v_i32_4& v) noexcept;
    [[nodiscard]] bool anyTrue3(const v_i32_4& v) noexcept;
    [[nodiscard]] bool anyFalse(const v_i32_4& v) noexcept;
    [[nodiscard]] bool anyFalse3(const v_i32_4& v) noexcept;

    [[nodiscard]] bool allTrue(const v_i32_4& v) noexcept;
    [[nodiscard]] bool allTrue3(const v_i32_4& v) noexcept;
    [[nodiscard]] bool allFalse(const v_i32_4& v) noexcept;
    [[nodiscard]] bool allFalse3(const v_i32_4& v) noexcept;

    // values[indices[i]] in lane i: a table read by an index per lane (each an element of the array)
    v_i32_4 gather(const v_i32_4::ValueType* values, const v_i32_4& indices) noexcept;
}
