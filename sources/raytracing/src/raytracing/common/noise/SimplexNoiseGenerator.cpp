#include "raytracing/common/noise/SimplexNoiseGenerator.h"
#include "../../../stdafx.h"

#include <vectorization.h>

namespace raytracer {
  namespace {
    // the UCRT's rand(), which MSVC and clang-cl both use, on a state of its own (srand(seed) sets it to seed), so
    // that the hash table stays that of srand and rand
    [[nodiscard]] Int crtRand(UInt_32 &state) noexcept {
      state = state * 214013 + 2531011;
      return static_cast<Int>((state >> 16) & 0x7fff);
    }
  }

  SimplexNoiseGenerator::SimplexNoiseGenerator(const unsigned int seed) noexcept : simplexGrid() {
    auto randomState = static_cast<UInt_32>(seed);
    for (ASizeT i{0}; i < N; ++i) {
      simplexGrid[i] = crtRand(randomState) % static_cast<Int>(B);
    }
  }

  Float SimplexNoiseGenerator::noise(const Float v) const noexcept {
    return noise3(Float4(v));
  }

  Float SimplexNoiseGenerator::noise(const Float4 &v) const noexcept {
    return noise3(v);
  }

  Float SimplexNoiseGenerator::noise2(const Float4 &v) const noexcept {
    return noise3(v);
  }

  Float SimplexNoiseGenerator::noise3(const Float4 &v) const noexcept {
    const auto ijk = floor(v + staticAverage<3, Float4::ValueType>(&v[0]));
    const auto uvw = v - ijk + Half<Float>() * staticAverage<3>(&ijk[0]);
    // the axes of the highest and the lowest offset by the same three comparisons: also where an offset is no number,
    // and each comparison false, their sum leaves the number of an axis
    const auto hi1 = select(x(uvw) >= y(uvw), Zero<Int>(), One<Int>());
    const auto hi2 = select(y(uvw) >= z(uvw), One<Int>(), Two<Int>());
    const auto hi = select(x(uvw) >= z(uvw), hi1, hi2);
    const auto lo1 = select(x(uvw) >= y(uvw), One<Int>(), Zero<Int>());
    const auto lo2 = select(y(uvw) >= z(uvw), Two<Int>(), One<Int>());
    const auto lo = select(x(uvw) >= z(uvw), lo2, lo1);
    // The simplex's four corners in the reference's order: the origin, then a step along the axis of the highest
    // offset, along the middle one and along the lowest. Corner c lies c / 6 nearer in every unskewed coordinate.
    const Float4 axes[3] = {OneX<Float4>(), OneY<Float4>(), OneZ<Float4>()};
    const Float4 corners[4] = {
        Zero<Float4>(), axes[hi], axes[hi] + axes[3 - hi - lo], axes[0] + axes[1] + axes[2]
    };
    Float4 offsets[4];
    Int hashes[4];
    for (auto c = Zero<ASizeT>(); c < 4; ++c) {
      offsets[c] = uvw - corners[c] + Float4(static_cast<Float>(c) / static_cast<Float>(6));
      hashes[c] = shuffle(convert<Int3>(ijk + corners[c]));
    }
    return kernels(
        Float4x4(offsets[0], offsets[1], offsets[2], offsets[3]), Int4(hashes[0], hashes[1], hashes[2], hashes[3])
    );
  }

  Float SimplexNoiseGenerator::noise4(const Float4 &v) const noexcept {
    return noise3(v);
  }

  Float SimplexNoiseGenerator::deviation() const noexcept {
    // measured over 200000 random points of noise3; the extremes reach about 3 times as far
    return static_cast<Float>(0.11);
  }

  Int SimplexNoiseGenerator::shuffle(const Int3 &ijk) const noexcept {
    // The sum over the bits b = 0 to 7 of the grid's entry at the bits b of i, j and k (as the entry's bits 2, 1 and
    // 0), i, j and k rotated by b % 3 (ijk, jki, kij, ijk, ...): the 8 bits in lanes
    const auto i = static_cast<UInt_32>(x(ijk));
    const auto j = static_cast<UInt_32>(y(ijk));
    const auto k = static_cast<UInt_32>(z(ijk));
    const auto bits = UInt8_32(0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u);
    const auto one = One<UInt8_32>();
    const auto first = (UInt8_32(i, j, k, i, j, k, i, j) >> bits) & one;
    const auto second = (UInt8_32(j, k, i, j, k, i, j, k) >> bits) & one;
    const auto third = (UInt8_32(k, i, j, k, i, j, k, i) >> bits) & one;
    const auto skews = (first << Two<Int_32>()) | (second << One<Int_32>()) | third;
    auto sum = Zero<Int>();
    for (auto lane = Zero<ASizeT>(); lane < UInt8_32::SIZE; ++lane) {
      sum += simplexGrid[skews[lane]];
    }
    return sum;
  }

  Float SimplexNoiseGenerator::kernels(const Float4x4 &offsets, const Int4 &hashes) noexcept {
    // one corner per lane: only x, y and z of the offsets (their w lanes hold leftovers of the skewing). The squared
    // kernel radius 0.6 is the reference's; it reaches slightly beyond the simplex (0.5 would end at its faces), which
    // leaves steps of up to about 1e-3 at the faces, small against the output range of about +-0.3. A corner farther
    // away adds nothing.
    const auto xyz = transpose(offsets);
    const auto &X = xyz.soaX;
    const auto &Y = xyz.soaY;
    const auto &Z = xyz.soaZ;
    const auto t = max(
        Float4(static_cast<Float>(0.6)) - multiplyAdd(X, X, multiplyAdd(Y, Y, Z * Z)), Zero<Float4>()
    );

    // the gradient of each corner by the bits of its hash
    const auto one = One<Int4>();
    const auto b5 = (hashes >> 5) & one;
    const auto b4 = (hashes >> 4) & one;
    const auto b3 = (hashes >> 3) & one;
    const auto b2 = hashes & Int4(4);
    const auto b1 = hashes & Int4(3);

    const auto b1eq0 = b1 == Zero<Int4>();
    const auto b1eq1 = b1 == one;
    const auto b1eq2 = b1 == Two<Int4>();
    auto p = select(b1eq1, X, select(b1eq2, Y, Z));
    auto q = select(b1eq1, Y, select(b1eq2, Z, X));
    auto r = select(b1eq1, Z, select(b1eq2, X, Y));
    p = select(b5 == b3, -p, p);
    q = select(b5 == b4, -q, q);
    r = select(b5 == (b4 ^ b3), r, -r);
    const auto tt = t * t;
    return horizontalSum(
        Float4(static_cast<Float>(8)) * tt * tt * (p + select(b1eq0, q + r, select(b2 == Zero<Int4>(), q, r)))
    );
  }
}
