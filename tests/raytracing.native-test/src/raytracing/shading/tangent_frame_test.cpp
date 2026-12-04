#include "raytracing_tests.h"

#include <raytracing/shading/tangent_frame.h>

namespace raytracer::test {
  TEST_CLASS(TangentFrameTest) {
  public:
    TEST_METHOD(framesAreOrthonormalAndRightHanded) {
      // the axes, both poles of z and directions all around
      auto normals = std::vector<Float4, AlignedAllocator<Float4>>{
          OneZ<Float4>(), Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()),
          OneX<Float4>(), Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()),
          OneY<Float4>(), Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())
      };
      for (auto i = 0; i < 200; ++i) {
        const auto f = static_cast<Float>(i);
        normals.push_back(normalize3(Float4(
            std::sin(f * static_cast<Float>(0.7)), std::cos(f * static_cast<Float>(1.3)),
            std::sin(f * static_cast<Float>(2.1) + One<Float>()), Zero<Float>()
        )));
      }
      for (const auto &normal : normals) {
        const auto frame = tangentFrame(normal);
        Assert::AreEqual(One<Float>(), length3(frame.row0), static_cast<Float>(1e-5), L"unit tangent", LINE_INFO());
        Assert::AreEqual(One<Float>(), length3(frame.row1), static_cast<Float>(1e-5), L"unit bitangent", LINE_INFO());
        Assert::AreEqual(
            Zero<Float>(), dot3(frame.row0, frame.row1), static_cast<Float>(1e-5), L"tangents perpendicular",
            LINE_INFO()
        );
        Assert::AreEqual(
            Zero<Float>(), dot3(frame.row0, normal), static_cast<Float>(1e-5), L"tangent in the plane", LINE_INFO()
        );
        Assert::AreEqual(
            Zero<Float>(), dot3(frame.row1, normal), static_cast<Float>(1e-5), L"bitangent in the plane", LINE_INFO()
        );
        Assert::AreEqual(
            Zero<Float>(), length3(cross3(frame.row0, frame.row1) - normal), static_cast<Float>(1e-5), L"right-handed",
            LINE_INFO()
        );
        Assert::IsTrue(allTrue(frame.row2 == zeroW(normal)), L"the normal", LINE_INFO());
        Assert::IsTrue(allTrue(frame.row3 == Zero<Float4>()), L"no fourth row", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), w(frame.row0) + w(frame.row1), L"directions", LINE_INFO());
      }
    }

    TEST_METHOD(framesTakeVectorsInAndOut) {
      const auto normal =
          normalize3(Float4(static_cast<Float>(0.3), static_cast<Float>(-0.8), Half<Float>(), Zero<Float>()));
      const auto frame = tangentFrame(normal);
      const auto v = Float4(static_cast<Float>(0.2), static_cast<Float>(0.7), static_cast<Float>(-0.4), Zero<Float>());
      Assert::AreEqual(
          dot3(v, normal), z(frame * v), static_cast<Float>(1e-6), L"the height above the plane", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), length3((frame * v) * frame - v), static_cast<Float>(1e-5), L"and back", LINE_INFO()
      );
    }
  };
}
