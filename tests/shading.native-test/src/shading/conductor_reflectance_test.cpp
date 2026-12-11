#include "shading_tests.h"

namespace shading::test {
  TEST_CLASS(ConductorReflectanceTest) {
  public:
    TEST_METHOD(reflectsByTheExactEquationsOfTheComplexIndex) {
      // references by the complex Fresnel equations (a script in double precision): the lanes' cosines and indices
      // n + ik, a dielectric (k = 0) among them, and 1 at a grazing angle
      const auto cosines = Float8(
          Half<Float>(), static_cast<Float>(0.1), One<Float>(), Zero<Float>(), static_cast<Float>(0.8), Half<Float>(),
          Half<Float>(), Half<Float>()
      );
      const auto n = Float8(
          static_cast<Float>(0.27), OneHalf<Float>(), static_cast<Float>(0.2), static_cast<Float>(2.9),
          static_cast<Float>(1.2), static_cast<Float>(0.27), static_cast<Float>(0.27), static_cast<Float>(0.27)
      );
      const auto k = Float8(
          static_cast<Float>(3.6), Zero<Float>(), static_cast<Float>(3), static_cast<Float>(3.3),
          static_cast<Float>(7.5), static_cast<Float>(3.6), static_cast<Float>(3.6), static_cast<Float>(3.6)
      );
      const auto expected = Float8(
          static_cast<Float>(0.9181209698), static_cast<Float>(0.5715925203), static_cast<Float>(0.9233716475),
          One<Float>(), static_cast<Float>(0.9198105552), static_cast<Float>(0.9181209698),
          static_cast<Float>(0.9181209698), static_cast<Float>(0.9181209698)
      );
      const auto reflectance = conductorReflectance(cosines, n, k);
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        Assert::AreEqual(expected[lane], reflectance[lane], static_cast<Float>(1e-5), L"reflectance", LINE_INFO());
      }
      // a dielectric's as fresnelReflectance gives it
      const auto glass = Float4(One<Float>() / OneHalf<Float>(), OneHalf<Float>(), One<Float>(), OneHalf<Float>());
      Assert::AreEqual(
          x(fresnelReflectance(Float4(static_cast<Float>(0.1)), glass)), reflectance[1], static_cast<Float>(1e-6),
          L"k = 0", LINE_INFO()
      );
    }
  };
}
