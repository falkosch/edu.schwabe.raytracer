#include "raytracing_tests.h"

#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/shaders/HDRImageShader.h>

namespace raytracer::test {
  // HDRImageShader::operator()(objectShader, intersection) returns
  //   image->sampleBilinear(intersection.texCoords)
  // The objectShader argument is unused.

  TEST_CLASS(HDRImageShaderTest) {
  public:
    TEST_METHOD(singlePixelImagePassesValueThrough) {
      HDRImage image{Size2{1, 1}};
      image[0] = Float4{static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75), One<Float>()};
      const HDRImageShader shader{image};
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.texCoords = Zero<Float4>();

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(static_cast<Float>(0.25), x(color), static_cast<Float>(1e-6), L"r", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(color), static_cast<Float>(1e-6), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.75), z(color), static_cast<Float>(1e-6), L"b", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(color), static_cast<Float>(1e-6), L"a", LINE_INFO());
    }

    TEST_METHOD(samplesDistinctTexelsFromTwoByTwoImage) {
      HDRImage image{Size2{2, 2}};
      image[0] = Float4{One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()};  // top-left
      image[1] = Float4{Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()};  // top-right
      image[2] = Float4{Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>()};  // bottom-left
      image[3] = Float4{One<Float>(), One<Float>(), Zero<Float>(), One<Float>()};  // bottom-right
      const HDRImageShader shader{image};
      const SceneObject object{"test"};
      FacetIntersection intersection{};

      // Samples at the texel centers, (i + 0.5) / 2, return the texels without blending.
      intersection.texCoords = Float4{static_cast<Float>(0.25), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>()};
      auto color = shader.sample(object, intersection);
      Assert::AreEqual(One<Float>(), x(color), static_cast<Float>(1e-6), L"(0.25,0.25) -> data[0] r", LINE_INFO());

      intersection.texCoords = Float4{static_cast<Float>(0.75), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>()};
      color = shader.sample(object, intersection);
      Assert::AreEqual(One<Float>(), y(color), static_cast<Float>(1e-6), L"(0.75,0.25) -> data[1] g", LINE_INFO());

      intersection.texCoords = Float4{static_cast<Float>(0.25), static_cast<Float>(0.75), Zero<Float>(), Zero<Float>()};
      color = shader.sample(object, intersection);
      Assert::AreEqual(One<Float>(), z(color), static_cast<Float>(1e-6), L"(0.25,0.75) -> data[2] b", LINE_INFO());

      intersection.texCoords = Float4{static_cast<Float>(0.75), static_cast<Float>(0.75), Zero<Float>(), Zero<Float>()};
      color = shader.sample(object, intersection);
      Assert::AreEqual(One<Float>(), x(color), static_cast<Float>(1e-6), L"(0.75,0.75) -> data[3] r", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(color), static_cast<Float>(1e-6), L"(0.75,0.75) -> data[3] g", LINE_INFO());
    }

    TEST_METHOD(preservesHDRRangeValues) {
      HDRImage image{Size2{1, 1}};
      image[0] = Float4{static_cast<Float>(4.5), static_cast<Float>(-0.25), static_cast<Float>(100), One<Float>()};
      const HDRImageShader shader{image};
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.texCoords = Zero<Float4>();

      const auto color = shader.sample(object, intersection);

      Assert::AreEqual(
          static_cast<Float>(4.5), x(color), static_cast<Float>(1e-6), L"value > 1 preserved", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(-0.25), y(color), static_cast<Float>(1e-6), L"negative preserved", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), z(color), static_cast<Float>(1e-6), L"large value preserved", LINE_INFO()
      );
    }

    TEST_METHOD(objectShaderArgumentIsUnused) {
      HDRImage image{Size2{1, 1}};
      image[0] = oneW(Float4(static_cast<Float>(0.42)));
      const HDRImageShader shader{image};
      const SceneObject objectA{"a"};
      const SceneObject objectB{"b"};
      FacetIntersection intersection{};
      intersection.texCoords = Float4{static_cast<Float>(0.3), static_cast<Float>(0.7), Zero<Float>(), Zero<Float>()};

      const auto colorA = shader.sample(objectA, intersection);
      const auto colorB = shader.sample(objectB, intersection);

      Assert::AreEqual(x(colorA), x(colorB), static_cast<Float>(1e-6), L"r same", LINE_INFO());
      Assert::AreEqual(y(colorA), y(colorB), static_cast<Float>(1e-6), L"g same", LINE_INFO());
      Assert::AreEqual(z(colorA), z(colorB), static_cast<Float>(1e-6), L"b same", LINE_INFO());
    }

    TEST_METHOD(passesItsWrapToTheImage) {
      // Bottom row black, top row white: at v = 1 Repeat blends both rows, ClampV reads the top row
      HDRImage image{Size2{1, 2}};
      image[0] = OneW<Float4>();
      image[1] = One<Float4>();
      const HDRImageShader repeating{image};
      const HDRImageShader clamping{image, TextureWrap::ClampV};
      const SceneObject object{"test"};
      FacetIntersection intersection{};
      intersection.texCoords = Float4{Half<Float>(), One<Float>(), Zero<Float>(), One<Float>()};

      Assert::AreEqual(
          Half<Float>(), x(repeating.sample(object, intersection)), static_cast<Float>(1e-6), L"Repeat", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), x(clamping.sample(object, intersection)), static_cast<Float>(1e-6), L"ClampV", LINE_INFO()
      );
    }
  };
}
