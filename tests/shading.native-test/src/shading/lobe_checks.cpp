#include "lobe_checks.h"

namespace shading::test {
  namespace {
    constexpr ASizeT Blocks = 64;
  }

  Float firstLane(const Float8 &values) {
    alignas(YMM_ALIGNMENT) Float lanes[Float8::SIZE];
    store(values, lanes);
    return lanes[0];
  }

  bool anyDirection(const Float4 &, const Float density) {
    return density > Zero<Float>();
  }

  void assertSamplesMatchTheLobe(
      const Lobe &lobe, const Float tolerance, const wchar_t *const message,
      bool (*const counts)(const Float4 &direction, Float density)
  ) {
    const auto offset = sequenceOffset2D(11u);
    auto checked = Zero<ASizeT>();
    for (ASizeT block = 0; block < Blocks; ++block) {
      Float8 xiX, xiY;
      sequencePoints2D(offset, block * Float8::SIZE, xiX, xiY);
      const auto samples = lobe.sample(xiX, xiY);
      alignas(YMM_ALIGNMENT) Float weights[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float densities[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float values[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float evaluatedDensities[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float fresnelCosines[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float evaluatedCosines[Float8::SIZE];
      Float3 directions[Float3x8::SIZE_SOA];
      store(samples.fresnelCosines, fresnelCosines);
      store(lobe.fresnelCosines(samples.directions), evaluatedCosines);
      store(samples.weights, weights);
      store(samples.densities, densities);
      store(lobe.evaluate(samples.directions), values);
      store(lobe.density(samples.directions), evaluatedDensities);
      store(samples.directions, directions);
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        if (!counts(convert<Float4>(directions[lane]), densities[lane])) {
          continue;
        }
        ++checked;
        Assert::AreEqual(
            densities[lane], evaluatedDensities[lane], tolerance * densities[lane] + tolerance, message, LINE_INFO()
        );
        const auto expected = weights[lane] * densities[lane];
        Assert::AreEqual(expected, values[lane], tolerance * expected + tolerance, message, LINE_INFO());
        Assert::AreEqual(fresnelCosines[lane], evaluatedCosines[lane], static_cast<Float>(1e-4), message, LINE_INFO());
      }
    }
    Assert::IsTrue(checked > Blocks * Float8::SIZE / 4, L"most samples count", LINE_INFO());
  }

  Float densityIntegral(const Lobe &lobe, const Float4 &axis) {
    constexpr ASizeT CosineSteps = 512;
    constexpr ASizeT AngleSteps = 1024;
    const auto frame = tangentFrame(axis);
    alignas(YMM_ALIGNMENT) static constexpr Float LaneIndices[Float8::SIZE] = {0, 1, 2, 3, 4, 5, 6, 7};
    auto sum = 0.0;
    for (ASizeT i = 0; i < CosineSteps; ++i) {
      const auto cosine = Float8((static_cast<Float>(i) + Half<Float>()) * Two<Float>() / static_cast<Float>(CosineSteps) - One<Float>());
      const auto sine = sqrt(max(One<Float8>() - cosine * cosine, Zero<Float8>()));
      for (ASizeT j = 0; j < AngleSteps; j += Float8::SIZE) {
        const auto phi = (Float8(LaneIndices) + Float8(static_cast<Float>(j) + Half<Float>()))
                         * Float8(Two<Float>() * Pi<Float>() / static_cast<Float>(AngleSteps));
        Float8 sinPhi, cosPhi;
        sincos(phi, sinPhi, cosPhi);
        alignas(YMM_ALIGNMENT) Float densities[Float8::SIZE];
        store(lobe.density(Float3x8(sine * cosPhi, sine * sinPhi, cosine) * frame), densities);
        for (const auto density : densities) {
          sum += static_cast<double>(density);
        }
      }
    }
    return static_cast<Float>(sum * 4.0 * 3.14159265358979323846 / static_cast<double>(CosineSteps * AngleSteps));
  }

  Float meanSampledCosine(const Lobe &lobe, const Float4 &axis) {
    const auto offset = sequenceOffset2D(5u);
    auto sum = 0.0;
    for (ASizeT block = 0; block < Blocks * 8; ++block) {
      Float8 xiX, xiY;
      sequencePoints2D(offset, block * Float8::SIZE, xiX, xiY);
      alignas(YMM_ALIGNMENT) Float cosines[Float8::SIZE];
      store(dot(lobe.sample(xiX, xiY).directions, convert<Float3>(axis)), cosines);
      for (const auto cosine : cosines) {
        sum += static_cast<double>(cosine);
      }
    }
    return static_cast<Float>(sum / static_cast<double>(Blocks * 8 * Float8::SIZE));
  }
}
