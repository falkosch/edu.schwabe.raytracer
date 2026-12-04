#include "raytracing_tests.h"

#include <raytracing/shading/shaders/ConcatenatingShader.h>
#include <raytracing/shading/shaders/ConstShader.h>
#include <raytracing/shading/shaders/MultiplyByConstShader.h>

#include <functional>

namespace raytracer::test {
  TEST_CLASS(ConcatenatingShaderTest) {
    struct Containment {};

    struct Intersection {};

    using TestShader = Shader<Containment, Intersection, Float4>;
    using TestConstShader = ConstShader<Containment, Intersection, Float4>;

    template <typename Functor>
    using TestConcatenatingShader = ConcatenatingShader<Containment, Intersection, Float4, Functor, TestShader, TestShader>;

  public:
    TEST_METHOD(multipliesTheSamplesOfBothShaders) {
      const TestConstShader left{Float4{Half<Float>(), Two<Float>(), One<Float>(), One<Float>()}};
      const TestConstShader right{
          Float4{static_cast<Float>(0.4), static_cast<Float>(0.25), static_cast<Float>(3), One<Float>()}
      };
      const TestConcatenatingShader<std::multiplies<Float4>> product{std::multiplies<Float4>{}, left, right};
      const TestShader &shader = product;

      const auto sample = shader.sample(Containment{}, Intersection{});

      Assert::AreEqual(static_cast<Float>(0.2), x(sample), static_cast<Float>(1e-6), L"x", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(sample), static_cast<Float>(1e-6), L"y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(sample), static_cast<Float>(1e-6), L"z", LINE_INFO());
      Assert::IsTrue(&product.getLeft() == &left, L"left operand", LINE_INFO());
      Assert::IsTrue(&product.getRight() == &right, L"right operand", LINE_INFO());
    }

    TEST_METHOD(passesTheLeftSampleFirst) {
      const TestConstShader left{One<Float4>()};
      const TestConstShader right{
          Float4{static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75), One<Float>()}
      };
      const TestConcatenatingShader<std::minus<Float4>> difference{std::minus<Float4>{}, left, right};

      const auto sample = difference.sample(Containment{}, Intersection{});

      Assert::AreEqual(static_cast<Float>(0.75), x(sample), static_cast<Float>(1e-6), L"x", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(sample), static_cast<Float>(1e-6), L"y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.25), z(sample), static_cast<Float>(1e-6), L"z", LINE_INFO());
    }

    TEST_METHOD(multiplyByConstShaderScalesTheOtherShader) {
      const TestConstShader other{Float4{Half<Float>(), One<Float>(), Two<Float>(), One<Float>()}};
      const MultiplyByConstShader<Containment, Intersection, Float4, TestShader> scaled{Two<Float4>(), other};

      const auto sample = scaled.sample(Containment{}, Intersection{});

      Assert::AreEqual(One<Float>(), x(sample), static_cast<Float>(1e-6), L"x", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), z(sample), static_cast<Float>(1e-6), L"z", LINE_INFO());
      Assert::AreEqual(Two<Float>(), x(scaled.getConstant()), L"constant", LINE_INFO());
      Assert::IsTrue(&scaled.getOtherShader() == &other, L"other shader", LINE_INFO());
      Assert::AreEqual(Half<Float>(), x(other.getConstant()), L"const shader's constant", LINE_INFO());
    }
  };
}
