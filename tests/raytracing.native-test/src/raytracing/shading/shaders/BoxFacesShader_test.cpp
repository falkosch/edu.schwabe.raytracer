#include "raytracing_tests.h"

#include <raytracing/scene/Resources.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/LightInfo.h>

namespace raytracer::test {
  TEST_CLASS(BoxFacesShaderTest) {
    // The shader's value at the face of the model-space normal
    static Float4 atFace(const Resources::BoxFacesMaterialShader &shader, const Float4 &normal) {
      const SceneObject object{"box"};
      FacetIntersection intersection{};
      intersection.msSurfaceNormal = normal;
      return shader.sample(object, intersection);
    }

  public:
    TEST_METHOD(onlyTheMaskedFacesTakeTheirValue) {
      // a box light emitting downwards and to the front: its other faces see the other value
      const auto shader = Resources::BoxFacesMaterialShader(
          LightInfo::faceBit(1, false) | LightInfo::faceBit(2, true), One<Float4>(), Zero<Float4>()
      );
      Assert::AreEqual(
          One<Float>(), x(atFace(shader, Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()))),
          L"bottom", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), x(atFace(shader, OneZ<Float4>())), L"front", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(atFace(shader, OneY<Float4>())), L"top", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), x(atFace(shader, Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()))),
          L"back", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), x(atFace(shader, OneX<Float4>())), L"right", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), x(atFace(shader, Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()))),
          L"left", LINE_INFO()
      );
    }

    TEST_METHOD(aNonEmittingFaceOfAnEmitterSeesNoEmittance) {
      SceneObject emitter{"emitter"};
      emitter.setEmittanceShader(std::make_unique<Resources::BoxFacesMaterialShader>(
          LightInfo::faceBit(1, false), zeroW(Float4(static_cast<Float>(3))), Zero<Float4>()
      ));
      FacetIntersection side{};
      side.msSurfaceNormal = OneX<Float4>();
      FacetIntersection bottom{};
      bottom.msSurfaceNormal = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>());
      Assert::IsFalse(emitter.emitsAt(side), L"the side", LINE_INFO());
      Assert::IsTrue(emitter.emitsAt(bottom), L"the emitting bottom", LINE_INFO());
    }
  };
}
