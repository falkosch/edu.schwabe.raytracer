#include "raytracing_tests.h"

#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>

namespace raytracer::test {
  // IntersectionNormalShader formula: (surfaceNormal * 0.5 + 0.5), with w forced to 1.
  // Maps unit-length normals from [-1,1] into [0,1] for visualization. The objectShader
  // argument is unused, but ObjectShader is abstract so SceneObject is the simplest concrete.

  TEST_CLASS(IntersectionNormalShaderTest) {
  public:
    TEST_METHOD(samplesNormalToColorRange) {
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.surfaceNormal = OneY<Float4>();
      const IntersectionNormalShader shader{};

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(Half<Float>(), x(color), static_cast<Float>(1e-6), L"normal x=0 -> 0.5", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(color), static_cast<Float>(1e-6), L"normal y=1 -> 1.0", LINE_INFO());
      Assert::AreEqual(Half<Float>(), z(color), static_cast<Float>(1e-6), L"normal z=0 -> 0.5", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(color), static_cast<Float>(1e-6), L"alpha forced to 1", LINE_INFO());
    }

    TEST_METHOD(negativeNormalMapsToZero) {
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.surfaceNormal = zeroW(NegativeOne<Float4>());
      const IntersectionNormalShader shader{};

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(Zero<Float>(), x(color), static_cast<Float>(1e-6), L"-1 -> 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(color), static_cast<Float>(1e-6), L"-1 -> 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(color), static_cast<Float>(1e-6), L"-1 -> 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(color), static_cast<Float>(1e-6), L"alpha forced to 1", LINE_INFO());
    }

    TEST_METHOD(positiveOneNormalMapsToOne) {
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.surfaceNormal = zeroW(One<Float4>());
      const IntersectionNormalShader shader{};

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(One<Float>(), x(color), static_cast<Float>(1e-6), L"1 -> 1", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(color), static_cast<Float>(1e-6), L"1 -> 1", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(color), static_cast<Float>(1e-6), L"1 -> 1", LINE_INFO());
    }

    TEST_METHOD(zeroNormalMapsToHalf) {
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.surfaceNormal = Zero<Float4>();
      const IntersectionNormalShader shader{};

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(Half<Float>(), x(color), static_cast<Float>(1e-6), L"0 -> 0.5", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(color), static_cast<Float>(1e-6), L"0 -> 0.5", LINE_INFO());
      Assert::AreEqual(Half<Float>(), z(color), static_cast<Float>(1e-6), L"0 -> 0.5", LINE_INFO());
    }

    TEST_METHOD(arbitraryNormalLinearMapping) {
      // For an arbitrary unit-length normal, each component should map to (n*0.5 + 0.5)
      const Float4 n =
          normalize3(Float4{static_cast<Float>(0.6), static_cast<Float>(0.8), Zero<Float>(), Zero<Float>()});
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.surfaceNormal = n;
      const IntersectionNormalShader shader{};

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(
          x(n) * Half<Float>() + Half<Float>(), x(color), static_cast<Float>(1e-6), L"x mapping", LINE_INFO()
      );
      Assert::AreEqual(
          y(n) * Half<Float>() + Half<Float>(), y(color), static_cast<Float>(1e-6), L"y mapping", LINE_INFO()
      );
      Assert::AreEqual(
          z(n) * Half<Float>() + Half<Float>(), z(color), static_cast<Float>(1e-6), L"z mapping", LINE_INFO()
      );
    }
  };
}
