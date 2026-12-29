#include "raytracing_tests.h"

#include "TempFile.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace raytracer::test {
  namespace {
    constexpr auto Header = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n";

    void writeFile(const std::filesystem::path& path, const std::string& header,
                   const std::vector<std::uint8_t>& bytes) {
      std::ofstream out(path, std::ios::binary | std::ios::trunc);
      out << header;
      out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    // A channel as Radiance reads it: the mantissa in the middle of its step 2^(e - 136)
    [[nodiscard]] Float rgbeValue(const int mantissa, const int exponent) {
      return (static_cast<Float>(mantissa) + Half<Float>()) * std::ldexp(One<Float>(), exponent - 136);
    }

    void assertTexel(const Float4& expected, const Float4& actual, const wchar_t* message) {
      Assert::AreEqual(x(expected), x(actual), message, LINE_INFO());
      Assert::AreEqual(y(expected), y(actual), message, LINE_INFO());
      Assert::AreEqual(z(expected), z(actual), message, LINE_INFO());
      Assert::AreEqual(w(expected), w(actual), message, LINE_INFO());
    }

    // The texel of the gray pixel (128, 128, 128, exponent)
    [[nodiscard]] Float4 gray(const int exponent) {
      return zeroW(Float4(rgbeValue(128, exponent)));
    }
  }

  TEST_CLASS(LoadRadianceHDRTest) {
  public:
    TEST_METHOD(decodesARunLengthEncodedScanline) {
      // the marker 2, 2 and the width, then each component: runs (128 + count, value) and literals (count, values)
      TempFile temp{".hdr"};
      writeFile(temp.path, std::string{Header} + "-Y 1 +X 8\n",
                {2, 2, 0, 8,
                 131, 200, 5, 10, 20, 30, 40, 50,     // red: 3 x 200, then 5 literal bytes
                 136, 128,                            // green: 8 x 128
                 8, 0, 1, 2, 3, 4, 5, 6, 7,           // blue: 8 literal bytes
                 136, 130});                          // exponent: 8 x 130
      const auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(8), x(loaded->getResolution()), L"width", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(1), y(loaded->getResolution()), L"height", LINE_INFO());
      const int reds[] = {200, 200, 200, 10, 20, 30, 40, 50};
      for (ASizeT i = 0; i < 8; ++i) {
        assertTexel(Float4{rgbeValue(reds[i], 130), rgbeValue(128, 130), rgbeValue(static_cast<int>(i), 130),
                           Zero<Float>()},
                    (*loaded)[i], L"pixel");
      }
    }

    TEST_METHOD(decodesOldStyleRuns) {
      // (1, 1, 1, n) repeats the pixel before n times, n << 8 times after another such pixel
      TempFile temp{".hdr"};
      writeFile(temp.path, std::string{Header} + "-Y 1 +X 260\n",
                {128, 128, 128, 129, 1, 1, 1, 3, 1, 1, 1, 1});
      const auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
      for (ASizeT i = 0; i < 260; ++i) {
        assertTexel(gray(129), (*loaded)[i], L"repeated pixel");
      }
    }

    TEST_METHOD(decodesFlatScanlines) {
      // a flat scanline as wide as an encoded one: its first pixel isn't the marker
      TempFile temp{".hdr"};
      std::vector<std::uint8_t> pixels;
      for (int i = 0; i < 8; ++i) {
        pixels.insert(pixels.end(), {128, 128, 128, static_cast<std::uint8_t>(120 + i)});
      }
      writeFile(temp.path, std::string{Header} + "-Y 1 +X 8\n", pixels);
      const auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
      for (ASizeT i = 0; i < 8; ++i) {
        assertTexel(gray(120 + static_cast<int>(i)), (*loaded)[i], L"pixel");
      }
    }

    TEST_METHOD(blackHasExponentZero) {
      TempFile temp{".hdr"};
      writeFile(temp.path, std::string{Header} + "-Y 1 +X 1\n", {0, 0, 0, 0});
      const auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
      assertTexel(Zero<Float4>(), (*loaded)[0], L"black");
    }

    TEST_METHOD(flipsTheRowOrder) {
      // -Y: the file's first scanline is the top row, HDRImage's row 0 the bottom one
      TempFile temp{".hdr"};
      writeFile(temp.path, std::string{Header} + "-Y 2 +X 1\n", {128, 128, 128, 120, 128, 128, 128, 121});
      auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"-Y loads", LINE_INFO());
      assertTexel(gray(120), (*loaded)[1], L"-Y: first scanline at the top");
      assertTexel(gray(121), (*loaded)[0], L"-Y: second scanline at the bottom");

      writeFile(temp.path, std::string{Header} + "+Y 2 +X 1\n", {128, 128, 128, 120, 128, 128, 128, 121});
      loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"+Y loads", LINE_INFO());
      assertTexel(gray(120), (*loaded)[0], L"+Y: first scanline at the bottom");
      assertTexel(gray(121), (*loaded)[1], L"+Y: second scanline at the top");
    }

    TEST_METHOD(readsTheOtherOrientations) {
      TempFile temp{".hdr"};
      // -X: right to left
      writeFile(temp.path, std::string{Header} + "-Y 1 -X 2\n", {128, 128, 128, 120, 128, 128, 128, 121});
      auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"-X loads", LINE_INFO());
      assertTexel(gray(120), (*loaded)[1], L"-X: first pixel at the right");
      assertTexel(gray(121), (*loaded)[0], L"-X: second pixel at the left");

      // transposed: the scanlines are the columns from the left, each from the top down
      writeFile(temp.path, std::string{Header} + "+X 2 -Y 2\n",
                {128, 128, 128, 120, 128, 128, 128, 121, 128, 128, 128, 122, 128, 128, 128, 123});
      loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"transposed loads", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(2), x(loaded->getResolution()), L"width", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(2), y(loaded->getResolution()), L"height", LINE_INFO());
      assertTexel(gray(120), (*loaded)[2], L"left column, top");
      assertTexel(gray(121), (*loaded)[0], L"left column, bottom");
      assertTexel(gray(122), (*loaded)[3], L"right column, top");
      assertTexel(gray(123), (*loaded)[1], L"right column, bottom");
    }

    TEST_METHOD(acceptsOtherProgramsAndVariables) {
      // any #? line, comments and other variables, no format line, CR LF line ends
      TempFile temp{".hdr"};
      writeFile(temp.path, "#?RGBE\r\n# made by hand\r\nVIEW=-vtv\r\n\r\n-Y 1 +X 1\r\n", {128, 128, 128, 129});
      const auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
      assertTexel(gray(129), (*loaded)[0], L"pixel");
    }

    TEST_METHOD(takesTheExposuresBack) {
      // the file's values are the scene's times all of them
      TempFile temp{".hdr"};
      writeFile(temp.path, "#?RADIANCE\nEXPOSURE=2.0\nEXPOSURE=4\n\n-Y 1 +X 1\n", {128, 128, 128, 132});
      const auto loaded = HDRImage::loadHDR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
      assertTexel(gray(129), (*loaded)[0], L"an eighth of the file's value");
      for (const std::string exposure : {"0", "-1", "bright", "inf", "nan"}) {
        writeFile(temp.path, "#?RADIANCE\nEXPOSURE=" + exposure + "\n\n-Y 1 +X 1\n", {128, 128, 128, 129});
        Assert::IsNull(HDRImage::loadHDR(temp.str()).get(), L"an exposure that can't be", LINE_INFO());
      }
    }

    TEST_METHOD(rejectsBrokenFiles) {
      TempFile temp{".hdr"};
      const auto rejected = [&temp](const std::string& header, const std::vector<std::uint8_t>& bytes) {
        writeFile(temp.path, header, bytes);
        return HDRImage::loadHDR(temp.str()) == nullptr;
      };
      const std::string onePixel = std::string{Header} + "-Y 1 +X 1\n";
      const std::string eightPixels = std::string{Header} + "-Y 1 +X 8\n";
      Assert::IsTrue(rejected("PF\n1 1\n-1.0\n", {0, 0, 0, 0}), L"no #? line", LINE_INFO());
      Assert::IsTrue(rejected("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n-Y 1 +X 1\n", {}), L"no empty line",
                     LINE_INFO());
      Assert::IsTrue(rejected("#?RADIANCE\nFORMAT=32-bit_rle_xyze\n\n-Y 1 +X 1\n", {128, 128, 128, 129}),
                     L"XYZE", LINE_INFO());
      Assert::IsTrue(rejected(std::string{Header} + "-Y 1 -Y 1\n", {128, 128, 128, 129}), L"axis twice",
                     LINE_INFO());
      Assert::IsTrue(rejected(std::string{Header} + "-Y 0 +X 1\n", {}), L"no rows", LINE_INFO());
      Assert::IsTrue(rejected(std::string{Header} + "Y 1 X 1\n", {128, 128, 128, 129}), L"no signs", LINE_INFO());
      Assert::IsTrue(rejected(std::string{Header} + "-Y 65536 +X 65536\n", {}), L"too large", LINE_INFO());
      Assert::IsTrue(rejected(onePixel, {128, 128, 128}), L"truncated flat pixel", LINE_INFO());
      Assert::IsTrue(rejected(onePixel, {1, 1, 1, 1}), L"a repeat without a pixel", LINE_INFO());
      Assert::IsTrue(rejected(std::string{Header} + "-Y 1 +X 2\n", {128, 128, 128, 129, 1, 1, 1, 2}),
                     L"a repeat beyond the scanline", LINE_INFO());
      Assert::IsTrue(rejected(eightPixels, {2, 2, 0, 9, 136, 1, 136, 1, 136, 1, 136, 1}), L"another width",
                     LINE_INFO());
      Assert::IsTrue(rejected(eightPixels, {2, 2, 0, 8, 137, 1, 136, 1, 136, 1, 136, 1}), L"a run too long",
                     LINE_INFO());
      Assert::IsTrue(rejected(eightPixels, {2, 2, 0, 8, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0}), L"a literal too long",
                     LINE_INFO());
      Assert::IsTrue(rejected(eightPixels, {2, 2, 0, 8, 0, 136, 1, 136, 1, 136, 1, 136, 1}), L"an empty literal",
                     LINE_INFO());
      Assert::IsTrue(rejected(eightPixels, {2, 2, 0, 8, 136, 1, 136, 1, 136}), L"truncated scanline",
                     LINE_INFO());
      Assert::IsTrue(rejected(std::string{Header} + "-Y 2 +X 8\n", {2, 2, 0, 8, 136, 1, 136, 1, 136, 1, 136, 1}),
                     L"a scanline missing", LINE_INFO());
      Assert::IsNull(HDRImage::loadHDR("this_file_should_not_exist_xyzzy.hdr").get(), L"missing file", LINE_INFO());
    }
  };
}
