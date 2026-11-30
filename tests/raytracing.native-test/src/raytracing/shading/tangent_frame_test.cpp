#include "raytracing_tests.h"

#include <raytracing/shading/tangent_frame.h>

namespace raytracer::test {
  TEST_CLASS(TangentFrameTest) {
  public:
    TEST_METHOD(framesAreOrthonormalAndRightHanded) {
      // the axes, both poles of z and directions all around
      auto normals = std::vector<Float4, AlignedAllocator<Float4>>{
          Float4(0.0f, 0.0f, 1.0f, 0.0f), Float4(0.0f, 0.0f, -1.0f, 0.0f), Float4(1.0f, 0.0f, 0.0f, 0.0f),
          Float4(-1.0f, 0.0f, 0.0f, 0.0f), Float4(0.0f, 1.0f, 0.0f, 0.0f), Float4(0.0f, -1.0f, 0.0f, 0.0f)
      };
      for (auto i = 0; i < 200; ++i) {
        const auto f = static_cast<Float>(i);
        normals.push_back(normalize3(Float4(std::sin(f * 0.7f), std::cos(f * 1.3f), std::sin(f * 2.1f + 1.0f), 0.0f)));
      }
      for (const auto &normal : normals) {
        const auto frame = tangentFrame(normal);
        Assert::AreEqual(1.0f, length3(frame.row0), 1e-5f, L"unit tangent", LINE_INFO());
        Assert::AreEqual(1.0f, length3(frame.row1), 1e-5f, L"unit bitangent", LINE_INFO());
        Assert::AreEqual(0.0f, dot3(frame.row0, frame.row1), 1e-5f, L"tangents perpendicular", LINE_INFO());
        Assert::AreEqual(0.0f, dot3(frame.row0, normal), 1e-5f, L"tangent in the plane", LINE_INFO());
        Assert::AreEqual(0.0f, dot3(frame.row1, normal), 1e-5f, L"bitangent in the plane", LINE_INFO());
        Assert::AreEqual(0.0f, length3(cross3(frame.row0, frame.row1) - normal), 1e-5f, L"right-handed", LINE_INFO());
        Assert::IsTrue(allTrue(frame.row2 == zeroW(normal)), L"the normal", LINE_INFO());
        Assert::IsTrue(allTrue(frame.row3 == Zero<Float4>()), L"no fourth row", LINE_INFO());
        Assert::AreEqual(0.0f, w(frame.row0) + w(frame.row1), L"directions", LINE_INFO());
      }
    }

    TEST_METHOD(framesTakeVectorsInAndOut) {
      const auto normal = normalize3(Float4(0.3f, -0.8f, 0.5f, 0.0f));
      const auto frame = tangentFrame(normal);
      const auto v = Float4(0.2f, 0.7f, -0.4f, 0.0f);
      Assert::AreEqual(dot3(v, normal), z(frame * v), 1e-6f, L"the height above the plane", LINE_INFO());
      Assert::AreEqual(0.0f, length3((frame * v) * frame - v), 1e-5f, L"and back", LINE_INFO());
    }
  };
}
