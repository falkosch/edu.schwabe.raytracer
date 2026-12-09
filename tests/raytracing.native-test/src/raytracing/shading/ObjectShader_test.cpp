#include "raytracing_tests.h"

#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/ConstShader.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>

namespace raytracer::test {
  TEST_CLASS(ObjectShaderTest) {
    using ConstMaterialShader = ConstShader<ObjectShader, FacetIntersection, Float4>;

    static ObjectShader::Material materialOf(const Float4 &transmittance) {
      ObjectShader::Material material;
      material.transmittance = std::make_unique<ConstMaterialShader>(transmittance);
      return material;
    }

  public:
    TEST_METHOD(anObjectWithoutATransmittanceDoesntTransmit) {
      const SceneObject object{"test"};
      Assert::IsFalse(object.mayTransmit(), L"no channel", LINE_INFO());
    }

    TEST_METHOD(aConstantTransmitsWithAbsorptionLengths) {
      SceneObject object{"test"};
      object.setTransmittanceShader(std::make_unique<ConstMaterialShader>(Zero<Float4>()));
      Assert::IsFalse(object.mayTransmit(), L"none", LINE_INFO());
      // a dielectric's reference distance in w is no length
      object.setTransmittanceShader(std::make_unique<ConstMaterialShader>(OneW<Float4>()));
      Assert::IsFalse(object.mayTransmit(), L"a distance alone", LINE_INFO());
      object.setTransmittanceShader(std::make_unique<ConstMaterialShader>(OneZ<Float4>()));
      Assert::IsTrue(object.mayTransmit(), L"in one channel", LINE_INFO());
      object.setMaterial(materialOf(Zero<Float4>()));
      Assert::IsFalse(object.mayTransmit(), L"a material without", LINE_INFO());
    }

    TEST_METHOD(anyOtherShaderMayTransmit) {
      SceneObject object{"test"};
      object.setTransmittanceShader(std::make_unique<IntersectionNormalShader>());
      Assert::IsTrue(object.mayTransmit(), L"a shader that varies", LINE_INFO());
    }

    TEST_METHOD(anOperandsMaterialMayTransmit) {
      SceneObject object{"test"};
      object.setMaterial(materialOf(Zero<Float4>()));
      std::vector<ObjectShader::Material> operands;
      operands.push_back(materialOf(Zero<Float4>()));
      operands.push_back(materialOf(OneX<Float4>()));
      object.setOperandMaterials(std::move(operands));
      Assert::IsTrue(object.mayTransmit(), L"the second operand's", LINE_INFO());
      object.setOperandMaterials({});
      Assert::IsFalse(object.mayTransmit(), L"without the operands", LINE_INFO());
    }
  };
}
