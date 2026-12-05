#include "raytracing/common/noise/PerlinNoiseGenerator.h"
#include "../../../stdafx.h"

#include "raytracing/common/Tools.h"

namespace raytracer {
  namespace {
    // the UCRT's rand(), which MSVC and clang-cl both use, on a state of its own (srand(seed) sets it to seed), so
    // that the permutations and gradients stay those of srand and rand
    [[nodiscard]] Int crtRand(UInt_32 &state) noexcept {
      state = state * 214013 + 2531011;
      return static_cast<Int>((state >> 16) & 0x7fff);
    }
  }

  PerlinNoiseGenerator::PerlinNoiseGenerator(const UInt_64 seed)
      : permutations(), permutationsCount(DefaultPermutationsCount),
        iPermutationsCount(static_cast<Int>(DefaultPermutationsCount)),
        iPermutationsCountS1(static_cast<Int>(DefaultPermutationsCount - One<ASizeT>())),
        fPermutationsCount(static_cast<Float>(DefaultPermutationsCount)) {
    auto randomState = static_cast<UInt_32>(seed);
    const auto permutationsOffset = Int4(iPermutationsCount);
    const Int4 permutationsScale = permutationsOffset + permutationsOffset;
    const auto permutationsNormalization = Float4(reciprocal(fPermutationsCount));

    // Initialize memory blocks
    const ASizeT permutationsCountExtended = permutationsCount + permutationsCount + Two<ASizeT>();
    permutations = AlignedAllocator<Int>::allocElements(permutationsCountExtended);
    gradients1 = std::make_unique<Float4[]>(permutationsCountExtended);
    gradients2 = std::make_unique<Float4[]>(permutationsCountExtended);
    gradients3 = std::make_unique<Float4[]>(permutationsCountExtended);
    gradients4 = std::make_unique<Float4[]>(permutationsCountExtended);

    // Initialize permutation and gradients tables
    for (ASizeT i = Zero<ASizeT>(); i < permutationsCount; ++i) {
      const Float4 randomPick =
          randomGradient(randomState, permutationsScale, permutationsOffset, permutationsNormalization);
      permutations[i] = static_cast<Int>(i);
      gradients1[i] = randomPick;
      // for multidimensional gradients, the gradients are normalized to still nicely fit into the [-1,1] range
      gradients2[i] = normalize(randomPick * Float4(One<Float>(), One<Float>()));
      gradients3[i] = normalize3(randomPick);
      gradients4[i] = normalize(randomPick);
    }

    // make the random permutations
    for (ASizeT i = Zero<ASizeT>(); i < permutationsCount; ++i)
      std::swap(permutations[i], permutations[crtRand(randomState) % iPermutationsCount]);

    // replicate values for the upper table-part
    for (ASizeT i = Zero<ASizeT>(); i < permutationsCountExtended - permutationsCount; ++i) {
      const ASizeT j = permutationsCount + i;
      permutations[j] = permutations[i];
      gradients1[j] = gradients1[i];
      gradients2[j] = gradients2[i];
      gradients3[j] = gradients3[i];
      gradients4[j] = gradients4[i];
    }
  }

  Float4 PerlinNoiseGenerator::randomGradient(UInt_32 &randomState, const Int4 &scale, const Int4 &offset,
                                              const Float4 &normalization) noexcept {
    // the lanes drawn from w to x, the order in which MSVC and clang-cl evaluated Int4(rand(), rand(), rand(), rand())
    const auto w = crtRand(randomState);
    const auto z = crtRand(randomState);
    const auto y = crtRand(randomState);
    const auto x = crtRand(randomState);
    const auto t = Int4(x, y, z, w);
    return convert<Float4>(t % scale - offset) * normalization;
  }

  void PerlinNoiseGenerator::setup(const Float &v, Int4 &b, Float4 &r) const noexcept {
    // the cell below v, also for negative v (a truncating cast would repeat the cell above zero)
    const Int bOffset = static_cast<Int>(vectorization::floor(v));
    const Float t = v - static_cast<Float>(bOffset);
    b = Int4(bOffset, bOffset + One<Int>()) & Int4(iPermutationsCount - One<Int>());
    r = Float4(t, t - One<Float>());
  }

  Float4 PerlinNoiseGenerator::splineCurve(const Float4 &t) noexcept {
    return t * t * (Float4(3) - t - t);
  }

  Float PerlinNoiseGenerator::noise(const Float4 &v) const noexcept {
    return this->noise4(v);
  }

  Float PerlinNoiseGenerator::deviation() const noexcept {
    // measured over 200000 random points of noise3 (0.17 in a plane z = 0 of the lattice); the extremes reach about
    // 3.5 times as far
    return static_cast<Float>(0.18);
  }

  Float PerlinNoiseGenerator::noise(const Float v) const noexcept {
    Int4 bx;
    Float4 rx;
    setup(v, bx, rx);
    const Float4 uv = rx * Float4(x(gradients1[permutations[x(bx)]]), x(gradients1[permutations[y(bx)]]));
    return mix(x(uv), y(uv), x(splineCurve(rx)));
  }

  Float PerlinNoiseGenerator::noise2(const Float4 &v) const noexcept {
    Int4 bx, by;
    Float4 rx, ry;
    setup(x(v), bx, rx);
    setup(y(v), by, ry);
    const auto ij = Int4(permutations[x(bx)], permutations[y(bx)]);
    const auto b0 = Int4(permutations[x(ij) + x(by)], permutations[x(ij) + y(by)]);
    const auto b1 = Int4(permutations[y(ij) + x(by)], permutations[y(ij) + y(by)]);
    const Float4 s = splineCurve(Float4(x(rx), x(ry)));
    const Float a =
        mix(dot3(Float4(x(rx), x(ry)), gradients2[x(b0)]), dot3(Float4(y(rx), x(ry)), gradients2[x(b1)]), x(s));
    const Float b =
        mix(dot3(Float4(x(rx), y(ry)), gradients2[y(b0)]), dot3(Float4(y(rx), y(ry)), gradients2[y(b1)]), x(s));
    return mix(a, b, y(s));
  }

  Float PerlinNoiseGenerator::noise3(const Float4 &v) const noexcept {
    // the cell below v, also for negative v, and the offsets from its lower and its upper corner
    const auto cell = floor(v);
    const auto lower = v - cell;
    const auto upper = lower - One<Float4>();
    const auto wrap = Int4(iPermutationsCount - One<Int>());
    const auto cells = convert<Int4>(cell);
    const auto lowerCell = cells & wrap;
    const auto upperCell = (cells + One<Int4>()) & wrap;
    const Int by[2] = {y(lowerCell), y(upperCell)};
    const Int bz[2] = {z(lowerCell), z(upperCell)};
    const Int bx[2] = {permutations[x(lowerCell)], permutations[x(upperCell)]};

    // The corners (i, j, k) of the cell, i to k being 0 for the lower and 1 for the upper bound: the four corners of
    // each i in the lanes 2 j + k. Their offsets from v are (rx[i], ry[j], rz[k]), and the gradients come
    // component-wise by a transpose, so that a group's four dot products are one chain.
    const auto ry = blend<false, false, true, true>(yyyy(lower), yyyy(upper));
    const auto rz = blend<false, true, false, true>(zzzz(lower), zzzz(upper));
    const auto corners = [&](const ASizeT i, const Float4 &rx) {
      const Int b0 = permutations[bx[i] + by[0]];
      const Int b1 = permutations[bx[i] + by[1]];
      const auto gradients = transpose(Float4x4(
          gradients3[b0 + bz[0]], gradients3[b0 + bz[1]], gradients3[b1 + bz[0]], gradients3[b1 + bz[1]]
      ));
      return multiplyAdd(rx, gradients.soaX, multiplyAdd(ry, gradients.soaY, rz * gradients.soaZ));
    };
    const auto s = splineCurve(lower);
    // along x between the two groups, then along y between the lanes' halves, then along z
    const auto alongX = mix(corners(0, xxxx(lower)), corners(1, xxxx(upper)), xxxx(s));
    const auto alongY = mix(xyxy(alongX), zwzw(alongX), yyyy(s));
    return mix(x(alongY), y(alongY), z(s));
  }

  Float PerlinNoiseGenerator::noise4(const Float4 &v) const noexcept {
    Int4 bx, by, bz, bw;
    Float4 rx, ry, rz, rw;
    setup(x(v), bx, rx);
    setup(y(v), by, ry);
    setup(z(v), bz, rz);
    setup(w(v), bw, rw);
    const auto ij = Int4(permutations[x(bx)], permutations[y(bx)]);
    const auto b0 = Int4(permutations[x(ij) + x(by)], permutations[x(ij) + y(by)]);
    const auto b1 = Int4(permutations[y(ij) + x(by)], permutations[y(ij) + y(by)]);
    const Float4 s = splineCurve(Float4(x(rx), x(ry), x(rz), x(rw)));

    // the gradient of corner (i, j, k, l) of the cell, i to l being 0 for the lower and 1 for the upper bound
    const auto corner = [&](const ASizeT i, const ASizeT j, const ASizeT k, const ASizeT l) {
      const auto bij = (i == Zero<ASizeT>() ? b0 : b1)[j];
      const auto gradient = gradients4[permutations[bij + bz[k]] + bw[l]];
      return dot(Float4(rx[i], ry[j], rz[k], rw[l]), gradient);
    };
    // interpolates the corners of one w bound
    const auto cube = [&](const ASizeT l) {
      const Float a = mix(corner(0, 0, 0, l), corner(1, 0, 0, l), x(s));
      const Float b = mix(corner(0, 1, 0, l), corner(1, 1, 0, l), x(s));
      const Float c = mix(corner(0, 0, 1, l), corner(1, 0, 1, l), x(s));
      const Float d = mix(corner(0, 1, 1, l), corner(1, 1, 1, l), x(s));
      return mix(mix(a, b, y(s)), mix(c, d, y(s)), z(s));
    };
    return mix(cube(0), cube(1), w(s));
  }
}
