#include "raytracing_tests.h"

#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>

namespace raytracer::test {
  TEST_CLASS(TopCapShaderTest) {
    // The shader's value where the model-space normal is
    static Float4 at(const Resources::TopCapMaterialShader &shader, const Float4 &normal) {
      const SceneObject object{"cap"};
      FacetIntersection intersection{};
      intersection.msSurfaceNormal = normal;
      return shader.sample(object, intersection);
    }

  public:
    TEST_METHOD(onlyTheTopCapTakesItsValue) {
      const auto shader = Resources::TopCapMaterialShader(One<Float4>(), Zero<Float4>());
      Assert::AreEqual(One<Float>(), x(at(shader, OneY<Float4>())), L"the top cap", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(at(shader, -OneY<Float4>())), L"the bottom cap", LINE_INFO());
      // a side leaning up as far as a form no wider than high leans in model space
      Assert::AreEqual(
          Zero<Float>(), x(at(shader, normalize3(Float4(Two<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())))),
          L"a side", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), x(at(shader, OneX<Float4>())), L"an upright side", LINE_INFO());
    }

    TEST_METHOD(aTiltedCapFacesAlongItsNormal) {
      const auto capNormal = normalize3(Float4(Zero<Float>(), One<Float>(), static_cast<Float>(0.6), Zero<Float>()));
      const auto shader = Resources::TopCapMaterialShader(One<Float4>(), Zero<Float4>(), capNormal);
      Assert::AreEqual(One<Float>(), x(at(shader, capNormal)), L"the tilted cap", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(at(shader, OneY<Float4>())), L"not +y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(at(shader, -capNormal)), L"the bottom", LINE_INFO());
    }
  };
}
