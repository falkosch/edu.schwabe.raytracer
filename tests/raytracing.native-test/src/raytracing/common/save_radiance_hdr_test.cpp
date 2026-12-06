#include "raytracing_tests.h"

#include "TempFile.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace raytracer::test {
  namespace {
    [[nodiscard]] std::string readFile(const std::filesystem::path& path) {
      std::ifstream in(path, std::ios::binary);
      return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    [[nodiscard]] std::string bytes(const std::vector<std::uint8_t>& values) {
      return {values.begin(), values.end()};
    }
  }

  TEST_CLASS(SaveRadianceHDRTest) {
  public:
    TEST_METHOD(writesTheHeaderAndTheTopRowFirst) {
      // a scanline narrower than 8 pixels is flat; 0.5 is 128 at exponent 0 (byte 128), 1 is 128 at exponent 1
      TempFile temp{".hdr"};
      HDRImage image{Size2{1, 2}};
      image[0] = Float4(One<Float>());
      image[1] = Half<Float4>();
      Assert::IsTrue(image.saveAsHDR(temp.str()), L"saveAsHDR succeeds", LINE_INFO());
      Assert::AreEqual(std::string{"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 1\n"}
                           + bytes({128, 128, 128, 128, 128, 128, 128, 129}),
                       readFile(temp.path), L"file", LINE_INFO());
    }

    TEST_METHOD(runLengthEncodesScanlinesFrom8Pixels) {
      // the marker 2, 2 and the width, then each component; 8 equal bytes are one run
      TempFile temp{".hdr"};
      HDRImage image{Size2{8, 1}};
      for (ASizeT i = 0; i < 8; ++i) {
        image[i] = Float4{One<Float>(), Half<Float>(), Two<Float>() * static_cast<Float>(i) / static_cast<Float>(8),
                          Zero<Float>()};
      }
      Assert::IsTrue(image.saveAsHDR(temp.str()), L"saveAsHDR succeeds", LINE_INFO());
      // the largest channel lies in [1, 2) (exponent byte 129, the mantissas' scale 128): 128 (red), 64 (green),
      // 32 i (blue), each component one code
      Assert::AreEqual(std::string{"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 8\n"}
                           + bytes({2, 2, 0, 8, 136, 128, 136, 64, 8, 0, 32, 64, 96, 128, 160, 192, 224, 136, 129}),
                       readFile(temp.path), L"file", LINE_INFO());
    }

    TEST_METHOD(clampsWhatTheFormatCannotHold) {
      // negative channels and NaN as 0, infinity as the largest value, the black limit 1e-32
      TempFile temp{".hdr"};
      HDRImage image{Size2{4, 1}};
      image[0] = Float4{NegativeOne<Float>(), std::numeric_limits<Float>::quiet_NaN(), Two<Float>(), Zero<Float>()};
      image[1] = Float4{std::numeric_limits<Float>::infinity(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
      image[2] = Float4(static_cast<Float>(1e-33));
      image[3] = zeroW(Float4(-std::numeric_limits<Float>::infinity()));
      Assert::IsTrue(image.saveAsHDR(temp.str()), L"saveAsHDR succeeds", LINE_INFO());
      Assert::AreEqual(std::string{"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 4\n"}
                           + bytes({0, 0, 128, 130, 255, 0, 0, 255, 0, 0, 0, 0, 0, 0, 0, 0}),
                       readFile(temp.path), L"file", LINE_INFO());
    }

    TEST_METHOD(failsForAnUnwritablePath) {
      const HDRImage image{Size2{1, 1}};
      Assert::IsFalse(image.saveAsHDR("this_directory_should_not_exist_xyzzy/image.hdr"), L"no directory",
                      LINE_INFO());
    }
  };
}
