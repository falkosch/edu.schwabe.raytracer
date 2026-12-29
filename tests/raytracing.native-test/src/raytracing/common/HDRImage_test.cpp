#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include "TempFile.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace raytracer::test {
  namespace {
    // A PFM file with the given header and float32 values, byte-swapped for a big-endian file
    void writePFM(const std::filesystem::path& path, const std::string& header, const std::vector<float>& values,
                  const bool bigEndian) {
      std::ofstream out(path, std::ios::binary | std::ios::trunc);
      out << header;
      for (const auto value : values) {
        const auto bits = std::bit_cast<std::uint32_t>(value);
        const auto stored = bigEndian ? std::byteswap(bits) : bits;
        out.write(reinterpret_cast<const char*>(&stored), sizeof(stored));
      }
    }

    void assertTexel(const Float4& expected, const Float4& actual, const wchar_t* message) {
      Assert::AreEqual(x(expected), x(actual), message, LINE_INFO());
      Assert::AreEqual(y(expected), y(actual), message, LINE_INFO());
      Assert::AreEqual(z(expected), z(actual), message, LINE_INFO());
      Assert::AreEqual(w(expected), w(actual), message, LINE_INFO());
    }
  }

  TEST_CLASS(HDRImageTest) {
  public:
    TEST_METHOD(defaultConstructsOneByOne) {
      const HDRImage image{};
      const auto resolution = image.getResolution();
      Assert::AreEqual(static_cast<Size2::ValueType>(1), x(resolution), L"default width",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(1), y(resolution), L"default height",
                       LINE_INFO());
    }

    TEST_METHOD(constructFromResolution) {
      const HDRImage image{Size2{4, 8}};
      const auto resolution = image.getResolution();
      Assert::AreEqual(static_cast<Size2::ValueType>(4), x(resolution), L"width 4",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(8), y(resolution), L"height 8",
                       LINE_INFO());
    }

    TEST_METHOD(operatorIndexReadWrite) {
      HDRImage image{Size2{2, 2}};
      image[0] = Float4{static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75), One<Float>()};
      Assert::AreEqual(static_cast<Float>(0.25), x(image[0]), L"r", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(image[0]), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.75), z(image[0]), L"b", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(image[0]), L"a", LINE_INFO());
    }

    TEST_METHOD(fromBitmapBlackStaysBlack) {
      Bitmap bitmap{Size2{1, 1}};
      bitmap[0] = 0;
      bitmap[1] = 0;
      bitmap[2] = 0;

      const HDRImage image{bitmap};

      Assert::AreEqual(Zero<Float>(), x(image[0]), static_cast<Float>(0.001), L"black R stays 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(image[0]), static_cast<Float>(0.001), L"black G stays 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(image[0]), static_cast<Float>(0.001), L"black B stays 0", LINE_INFO());
    }

    TEST_METHOD(fromBitmapWComponentIsZero) {
      Bitmap bitmap{Size2{1, 1}};
      bitmap[0] = 128;
      bitmap[1] = 128;
      bitmap[2] = 128;

      const HDRImage image{bitmap};

      Assert::AreEqual(
          Zero<Float>(), w(image[0]), static_cast<Float>(1e-6), L"W is zero after conversion", LINE_INFO()
      );
    }

    TEST_METHOD(fromBitmapBrighterInputProducesHigherValues) {
      Bitmap bitmap{Size2{2, 1}};
      bitmap[0] = 64;
      bitmap[1] = 64;
      bitmap[2] = 64;
      bitmap[3] = 200;
      bitmap[4] = 200;
      bitmap[5] = 200;

      const HDRImage image{bitmap};

      Assert::IsTrue(x(image[0]) < x(image[1]), L"brighter input → higher output", LINE_INFO());
      Assert::IsTrue(y(image[0]) < y(image[1]), L"brighter input → higher output G", LINE_INFO());
      Assert::IsTrue(z(image[0]) < z(image[1]), L"brighter input → higher output B", LINE_INFO());
    }

    TEST_METHOD(fromBitmapValuesAreNonNegative) {
      Bitmap bitmap{Size2{1, 1}};
      bitmap[0] = 128;
      bitmap[1] = 64;
      bitmap[2] = 200;

      const HDRImage image{bitmap};

      Assert::IsTrue(x(image[0]) >= Zero<Float>(), L"R non-negative", LINE_INFO());
      Assert::IsTrue(y(image[0]) >= Zero<Float>(), L"G non-negative", LINE_INFO());
      Assert::IsTrue(z(image[0]) >= Zero<Float>(), L"B non-negative", LINE_INFO());
    }

    TEST_METHOD(hdrImageStoresValuesGreaterThanOne) {
      HDRImage image{Size2{1, 1}};
      image[0] = Float4{static_cast<Float>(2.5), static_cast<Float>(5), static_cast<Float>(100), One<Float>()};
      Assert::AreEqual(static_cast<Float>(2.5), x(image[0]), L"x > 1 preserved", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), y(image[0]), L"y > 1 preserved", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(100), z(image[0]), L"z >> 1 preserved", LINE_INFO());
    }

    TEST_METHOD(hdrImageStoresNegativeValues) {
      HDRImage image{Size2{1, 1}};
      image[0] = Float4{-Half<Float>(), NegativeTwo<Float>(), static_cast<Float>(-100), One<Float>()};
      Assert::AreEqual(-Half<Float>(), x(image[0]), L"negative x preserved", LINE_INFO());
      Assert::AreEqual(NegativeTwo<Float>(), y(image[0]), L"negative y preserved", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(-100), z(image[0]), L"large negative z preserved", LINE_INFO());
    }

    TEST_METHOD(bitmapRoundTripKeepsTheChannelOrder) {
      // Bitmap(HDRImage) stores b,g,r and HDRImage(Bitmap) reads them back as r,g,b
      HDRImage image{Size2{1, 1}};
      image[0] = OneX<Float4>();
      const HDRImage roundTrip{Bitmap{image}, false};
      Assert::AreEqual(One<Float>(), x(roundTrip[0]), static_cast<Float>(1e-6), L"red stays red", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(roundTrip[0]), static_cast<Float>(1e-6), L"blue stays dark", LINE_INFO());
    }

    TEST_METHOD(fromBitmapReadsBlueGreenRed) {
      Bitmap bitmap{Size2{1, 1}};
      bitmap[0] = 255; // B
      bitmap[1] = 0;   // G
      bitmap[2] = 0;   // R
      const HDRImage image{bitmap, false};
      Assert::AreEqual(Zero<Float>(), x(image[0]), static_cast<Float>(1e-6), L"r", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(image[0]), static_cast<Float>(1e-6), L"b", LINE_INFO());
    }

    TEST_METHOD(saveAsPFMLoadPFMRoundTrip) {
      // values beyond [0, 1] survive exactly, as 32-bit floats (what PFM stores); w isn't stored
      TempFile temp{".pfm"};
      HDRImage image{Size2{3, 2}};
      for (ASizeT i = 0; i < 6; ++i) {
        const auto f = static_cast<Float>(i);
        image[i] = Float4{
            f * OneHalf<Float>() - Two<Float>(), f * static_cast<Float>(100) + static_cast<Float>(0.1),
            One<Float>() / (f + static_cast<Float>(3)), static_cast<Float>(7)
        };
      }
      Assert::IsTrue(image.saveAsPFM(temp.str()), L"saveAsPFM succeeds", LINE_INFO());

      const auto loaded = HDRImage::loadPFM(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadPFM succeeds", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(3), x(loaded->getResolution()), L"width", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(2), y(loaded->getResolution()), L"height", LINE_INFO());
      for (ASizeT i = 0; i < 6; ++i) {
        assertTexel(zeroW(convert<Float4>(convert<Float4_32>(image[i]))), (*loaded)[i], L"texel");
      }
    }

    TEST_METHOD(saveAsPFMWritesLittleEndianColorHeader) {
      TempFile temp{".pfm"};
      HDRImage image{Size2{3, 2}};
      Assert::IsTrue(image.saveAsPFM(temp.str()), L"saveAsPFM succeeds", LINE_INFO());
      std::ifstream in(temp.path, std::ios::binary);
      std::string header(12, '\0');
      in.read(header.data(), static_cast<std::streamsize>(header.size()));
      Assert::AreEqual(std::string{"PF\n3 2\n-1.0\n"}, header, L"header", LINE_INFO());
      in.seekg(0, std::ios::end);
      Assert::AreEqual(static_cast<std::streamoff>(12 + 3 * 2 * 3 * 4), static_cast<std::streamoff>(in.tellg()),
                       L"three float32 per pixel", LINE_INFO());
    }

    TEST_METHOD(loadPFMReadsTheBottomRowFirst) {
      // PFM and HDRImage both store the bottom row first
      TempFile temp{".pfm"};
      writePFM(temp.path, "PF\n1 2\n-1.0\n", {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f}, false);
      const auto loaded = HDRImage::loadPFM(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadPFM succeeds", LINE_INFO());
      assertTexel(Float4{One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()}, (*loaded)[0], L"row 0");
      assertTexel(
          Float4{static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), Zero<Float>()}, (*loaded)[1],
          L"row 1"
      );
    }

    TEST_METHOD(loadPFMReadsBigEndianFiles) {
      TempFile temp{".pfm"};
      writePFM(temp.path, "PF\n1 1\n1.0\n", {0.25f, -3.0f, 1e6f}, true);
      const auto loaded = HDRImage::loadPFM(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadPFM succeeds", LINE_INFO());
      assertTexel(
          Float4{static_cast<Float>(0.25), static_cast<Float>(-3), static_cast<Float>(1e6), Zero<Float>()},
          (*loaded)[0], L"swapped bytes"
      );
    }

    TEST_METHOD(loadPFMSpreadsGrayscaleOverTheChannels) {
      TempFile temp{".pfm"};
      writePFM(temp.path, "Pf\n2 1\n-1.0\n", {0.5f, 8.0f}, false);
      const auto loaded = HDRImage::loadPFM(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadPFM succeeds", LINE_INFO());
      assertTexel(zeroW(Half<Float4>()), (*loaded)[0], L"first pixel");
      assertTexel(zeroW(Float4(static_cast<Float>(8))), (*loaded)[1], L"second pixel");
    }

    TEST_METHOD(loadPFMMultipliesByTheScale) {
      TempFile temp{".pfm"};
      writePFM(temp.path, "PF\n1 1\n-2.5\n", {1.0f, 2.0f, 4.0f}, false);
      const auto loaded = HDRImage::loadPFM(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadPFM succeeds", LINE_INFO());
      assertTexel(
          Float4{static_cast<Float>(2.5), static_cast<Float>(5), static_cast<Float>(10), Zero<Float>()}, (*loaded)[0],
          L"2.5 times the file's values"
      );
    }

    TEST_METHOD(loadPFMRejectsBrokenFiles) {
      TempFile temp{".pfm"};
      writePFM(temp.path, "PF\n2 2\n-1.0\n", {1.0f, 2.0f, 3.0f}, false);
      Assert::IsNull(HDRImage::loadPFM(temp.str()).get(), L"truncated", LINE_INFO());
      // (before anything of that size is allocated)
      writePFM(temp.path, "PF\n4000000000 4000000000\n-1.0\n", {1.0f, 2.0f, 3.0f}, false);
      Assert::IsNull(HDRImage::loadPFM(temp.str()).get(), L"far beyond the file", LINE_INFO());
      writePFM(temp.path, "P6\n1 1\n255\n", {}, false);
      Assert::IsNull(HDRImage::loadPFM(temp.str()).get(), L"PPM", LINE_INFO());
      writePFM(temp.path, "PF\n1 1\n0.0\n", {1.0f, 2.0f, 3.0f}, false);
      Assert::IsNull(HDRImage::loadPFM(temp.str()).get(), L"zero scale", LINE_INFO());
      Assert::IsNull(HDRImage::loadPFM("this_file_should_not_exist_xyzzy.pfm").get(), L"missing file", LINE_INFO());
    }

    TEST_METHOD(saveAsHDRLoadHDRRoundTrip) {
      // within RGBE's precision: each channel within 2^-8 of the pixel's largest one; values beyond [0, 1], tiny and
      // huge ones, black. 9 pixels wide (run-length encoded scanlines) and 3 (flat ones)
      const Float4 texels[] = {
          Zero<Float4>(),
          Float4{static_cast<Float>(1e-30), static_cast<Float>(3e-31), Zero<Float>(), Zero<Float>()},
          Float4{static_cast<Float>(1e30), static_cast<Float>(5e29), static_cast<Float>(1e28), Zero<Float>()},
          Float4{static_cast<Float>(0.25), static_cast<Float>(3.7), static_cast<Float>(12.5), Zero<Float>()},
          Float4{One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{static_cast<Float>(100), static_cast<Float>(0.01), One<Float>(), Zero<Float>()},
          Float4{static_cast<Float>(0.7), static_cast<Float>(0.7), static_cast<Float>(0.7), Zero<Float>()},
      };
      constexpr ASizeT TexelCount = std::size(texels);
      for (const ASizeT width : {ASizeT{9}, ASizeT{3}}) {
        TempFile temp{".hdr"};
        HDRImage image{Size2{width, 2}};
        for (ASizeT i = 0; i < 2 * width; ++i) {
          image[i] = texels[i % TexelCount] * static_cast<Float>(1 + i / TexelCount);
        }
        Assert::IsTrue(image.saveAsHDR(temp.str()), L"saveAsHDR succeeds", LINE_INFO());

        const auto loaded = HDRImage::loadHDR(temp.str());
        Assert::IsNotNull(loaded.get(), L"loadHDR succeeds", LINE_INFO());
        Assert::AreEqual(width, x(loaded->getResolution()), L"width", LINE_INFO());
        Assert::AreEqual(static_cast<Size2::ValueType>(2), y(loaded->getResolution()), L"height", LINE_INFO());
        for (ASizeT i = 0; i < 2 * width; ++i) {
          const auto tolerance = max3(image[i]) / static_cast<Float>(256) * static_cast<Float>(1 + 1e-6);
          const auto difference = abs(zeroW(image[i]) - (*loaded)[i]);
          Assert::IsTrue(max3(difference) <= tolerance, L"within the precision", LINE_INFO());
          Assert::AreEqual(Zero<Float>(), w((*loaded)[i]), L"w is 0", LINE_INFO());
        }
        assertTexel(Zero<Float4>(), (*loaded)[0], L"black stays black");
      }
    }

    TEST_METHOD(saveAsEXRLoadEXRRoundTripWithFloats) {
      // exact, as 32-bit floats: negative, tiny, huge and infinite values, black; w isn't stored
      TempFile temp{".exr"};
      HDRImage image{Size2{3, 2}};
      image[0] = Zero<Float4>();
      image[1] =
          Float4{std::ldexp(One<Float>(), -100), std::ldexp(One<Float>(), 100), NegativeOne<Float>(), One<Float>()};
      image[2] = Float4{std::numeric_limits<Float>::infinity(), static_cast<Float>(0.1), static_cast<Float>(1e-30),
                        Zero<Float>()};
      image[3] = Float4{static_cast<Float>(3.7), static_cast<Float>(12.5), static_cast<Float>(-1e20), Two<Float>()};
      image[4] = Float4(static_cast<Float>(65536));
      image[5] = Float4{static_cast<Float>(0.7), static_cast<Float>(1e-3), static_cast<Float>(1e5), Zero<Float>()};
      Assert::IsTrue(image.saveAsEXR(temp.str(), EXRPixelType::Float), L"saveAsEXR succeeds", LINE_INFO());

      const auto loaded = HDRImage::loadEXR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadEXR succeeds", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(3), x(loaded->getResolution()), L"width", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(2), y(loaded->getResolution()), L"height", LINE_INFO());
      for (ASizeT i = 0; i < 6; ++i) {
        assertTexel(zeroW(convert<Float4>(convert<Float4_32>(image[i]))), (*loaded)[i], L"texel");
      }
    }

    TEST_METHOD(saveAsEXRLoadEXRRoundTripWithHalfFloats) {
      // within half floats' precision: 2^-11 of the value for normal halves, 2^-25 below them (6.1e-5); values beyond
      // 65504 become infinite
      TempFile temp{".exr"};
      HDRImage image{Size2{2, 2}};
      image[0] = Zero<Float4>();
      image[1] = Float4{static_cast<Float>(1e-6), static_cast<Float>(3e-4), static_cast<Float>(-0.37), Zero<Float>()};
      image[2] = Float4{static_cast<Float>(3.7), static_cast<Float>(12.5), static_cast<Float>(60000), Zero<Float>()};
      image[3] = Float4{static_cast<Float>(0.7), static_cast<Float>(1e5), static_cast<Float>(1000.3), Zero<Float>()};
      Assert::IsTrue(image.saveAsEXR(temp.str(), EXRPixelType::Half), L"saveAsEXR succeeds", LINE_INFO());

      const auto loaded = HDRImage::loadEXR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadEXR succeeds", LINE_INFO());
      assertTexel(Zero<Float4>(), (*loaded)[0], L"black");
      Assert::IsTrue(std::isinf(y((*loaded)[3])), L"beyond the range", LINE_INFO());
      for (const ASizeT i : {ASizeT{1}, ASizeT{2}, ASizeT{3}}) {
        const Float originals[] = {x(image[i]), y(image[i]), z(image[i])};
        const Float values[] = {x((*loaded)[i]), y((*loaded)[i]), z((*loaded)[i])};
        for (int c = 0; c < 3; ++c) {
          if (std::abs(originals[c]) > static_cast<Float>(65504)) {
            continue;
          }
          const auto tolerance =
              std::max(std::abs(originals[c]) * std::ldexp(One<Float>(), -11), std::ldexp(One<Float>(), -25));
          Assert::AreEqual(originals[c], values[c], tolerance, L"within the precision", LINE_INFO());
        }
        Assert::AreEqual(Zero<Float>(), w((*loaded)[i]), L"w is 0", LINE_INFO());
      }
    }

    TEST_METHOD(hdrToBitmapClampsValuesGreaterThanOne) {
      HDRImage image{Size2{1, 1}};
      image[0] = Float4{Two<Float>(), static_cast<Float>(5), static_cast<Float>(100), One<Float>()};
      const Bitmap clamped{image};
      Assert::AreEqual(static_cast<int>(255), static_cast<int>(clamped[0]),
                       L"channel 0 clamps to 255", LINE_INFO());
      Assert::AreEqual(static_cast<int>(255), static_cast<int>(clamped[1]),
                       L"channel 1 clamps to 255", LINE_INFO());
      Assert::AreEqual(static_cast<int>(255), static_cast<int>(clamped[2]),
                       L"channel 2 clamps to 255", LINE_INFO());
    }

    TEST_METHOD(hdrToBitmapClampsNegativeValuesToZero) {
      HDRImage image{Size2{1, 1}};
      image[0] = Float4{NegativeOne<Float>(), static_cast<Float>(-50), static_cast<Float>(-0.001), One<Float>()};
      const Bitmap clamped{image};
      Assert::AreEqual(static_cast<int>(0), static_cast<int>(clamped[0]),
                       L"channel 0 clamps to 0", LINE_INFO());
      Assert::AreEqual(static_cast<int>(0), static_cast<int>(clamped[1]),
                       L"channel 1 clamps to 0", LINE_INFO());
      Assert::AreEqual(static_cast<int>(0), static_cast<int>(clamped[2]),
                       L"channel 2 clamps to 0", LINE_INFO());
    }

    TEST_METHOD(hdrImageStoresNaN) {
      HDRImage image{Size2{1, 1}};
      const auto nan = std::numeric_limits<Float>::quiet_NaN();
      image[0] = Float4{nan, nan, nan, One<Float>()};
      Assert::IsTrue(std::isnan(x(image[0])), L"NaN in x preserved", LINE_INFO());
      Assert::IsTrue(std::isnan(y(image[0])), L"NaN in y preserved", LINE_INFO());
      Assert::IsTrue(std::isnan(z(image[0])), L"NaN in z preserved", LINE_INFO());
    }

    TEST_METHOD(hdrImageStoresInfinity) {
      HDRImage image{Size2{1, 1}};
      const auto inf = std::numeric_limits<Float>::infinity();
      image[0] = Float4{inf, -inf, inf, One<Float>()};
      Assert::IsTrue(std::isinf(x(image[0])), L"+inf preserved", LINE_INFO());
      Assert::IsTrue(std::isinf(y(image[0])) && y(image[0]) < Zero<Float>(), L"-inf preserved",
                     LINE_INFO());
      Assert::IsTrue(std::isinf(z(image[0])), L"+inf z preserved", LINE_INFO());
    }

    TEST_METHOD(normalizeEachChannelMapsToZeroOne) {
      HDRImage image{Size2{2, 1}};
      image[0] = Float4{Two<Float>(), static_cast<Float>(4), static_cast<Float>(6), One<Float>()};
      image[1] = Float4{static_cast<Float>(4), static_cast<Float>(8), static_cast<Float>(12), One<Float>()};
      image.normalizeEachChannel();
      Assert::AreEqual(Zero<Float>(), x(image[0]), static_cast<Float>(0.001), L"min x -> 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(image[1]), static_cast<Float>(0.001), L"max x -> 1", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(image[0]), static_cast<Float>(0.001), L"min y -> 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(image[1]), static_cast<Float>(0.001), L"max y -> 1", LINE_INFO());
    }

    // A channel too wide for a normal scale (a depth map's fourth: a missed ray's reach) maps to 0, the others as ever
    TEST_METHOD(normalizeEachChannelMapsAChannelOfASubnormalScaleToZero) {
      HDRImage image{Size2{2, 1}};
      const auto reach = std::numeric_limits<Float>::max();
      image[0] = Float4{Two<Float>(), static_cast<Float>(4), static_cast<Float>(6), One<Float>()};
      image[1] = Float4{static_cast<Float>(4), static_cast<Float>(8), static_cast<Float>(12), reach};
      image.normalizeEachChannel();
      Assert::AreEqual(Zero<Float>(), x(image[0]), static_cast<Float>(0.001), L"min x -> 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(image[1]), static_cast<Float>(0.001), L"max x -> 1", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(image[1]), static_cast<Float>(0.001), L"max z -> 1", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(image[0]), L"w -> 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(image[1]), L"w -> 0 at the reach", LINE_INFO());
    }

    // The depths where every ray misses, the timings of an empty image: no range, whose reciprocal is infinite
    TEST_METHOD(normalizeEachChannelMapsAConstantChannelToZero) {
      HDRImage image{Size2{2, 1}};
      image[0] = Float4{Two<Float>(), static_cast<Float>(4), Zero<Float>(), One<Float>()};
      image[1] = Float4{Two<Float>(), static_cast<Float>(8), Zero<Float>(), One<Float>()};
      image.normalizeEachChannel();
      for (const ASizeT pixel : {0, 1}) {
        Assert::AreEqual(Zero<Float>(), x(image[pixel]), L"2 everywhere", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), z(image[pixel]), L"0 everywhere", LINE_INFO());
      }
      Assert::AreEqual(One<Float>(), y(image[1]), static_cast<Float>(0.001), L"the others as ever", LINE_INFO());
    }

    TEST_METHOD(sampleBilinearAtTexelCenter) {
      HDRImage image{Size2{2, 2}};
      image[0] = Float4{One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()};
      image[1] = Float4{Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()};
      image[2] = Float4{Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>()};
      image[3] = One<Float4>();

      // texel i's center lies at (i + 0.5) / 2
      const auto first = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>()}
      );
      const auto last = image.sampleBilinear(
          Float4{static_cast<Float>(0.75), static_cast<Float>(0.75), Zero<Float>(), Zero<Float>()}
      );
      Assert::AreEqual(One<Float>(), x(first), static_cast<Float>(0.001), L"texel 0 x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(first), static_cast<Float>(0.001), L"texel 0 y", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(last), static_cast<Float>(0.001), L"texel 3 y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(last), static_cast<Float>(0.001), L"texel 3 z", LINE_INFO());
    }

    // 2 columns, 4 rows: x is the row (row 0 at v = 0), y the column. Row centers at v = 0.125, 0.375, 0.625 and
    // 0.875, column centers at u = 0.25 and 0.75.
    static void fillRowsAndColumns(HDRImage &image) {
      for (auto row = Zero<ASizeT>(); row < 4; ++row) {
        for (auto column = Zero<ASizeT>(); column < 2; ++column) {
          image[row * 2 + column] =
              Float4{static_cast<Float>(row), static_cast<Float>(column), Zero<Float>(), One<Float>()};
        }
      }
    }

    TEST_METHOD(sampleBilinearRepeatBlendsTheEdgesWithEachOther) {
      HDRImage image{Size2{2, 4}};
      fillRowsAndColumns(image);

      const auto top =
          image.sampleBilinear(Float4{static_cast<Float>(0.25), One<Float>(), Zero<Float>(), Zero<Float>()});
      const auto bottom =
          image.sampleBilinear(Float4{static_cast<Float>(0.25), Zero<Float>(), Zero<Float>(), Zero<Float>()});
      const auto topRow = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(0.875), Zero<Float>(), Zero<Float>()}
      );
      const auto beyond = image.sampleBilinear(
          Float4{static_cast<Float>(1.25), static_cast<Float>(-0.625), Zero<Float>(), Zero<Float>()}
      );

      Assert::AreEqual(
          OneHalf<Float>(), x(top), static_cast<Float>(1e-5), L"v = 1: half row 3, half row 0", LINE_INFO()
      );
      Assert::AreEqual(OneHalf<Float>(), x(bottom), static_cast<Float>(1e-5), L"v = 0: the same seam", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), x(topRow), static_cast<Float>(1e-5), L"row 3's center", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(beyond), static_cast<Float>(1e-5), L"v = -0.625 is row 1", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(beyond), static_cast<Float>(1e-5), L"u = 1.25 is column 0", LINE_INFO());
    }

    TEST_METHOD(sampleBilinearClampVKeepsThePolesApart) {
      HDRImage image{Size2{2, 4}};
      fillRowsAndColumns(image);

      const auto top = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), One<Float>(), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto nearTop = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(0.9375), Zero<Float>(), Zero<Float>()},
          TextureWrap::ClampV
      );
      const auto justBelowTop = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(0.99), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto bottom = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), Zero<Float>(), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto nearBottom = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(0.0625), Zero<Float>(), Zero<Float>()},
          TextureWrap::ClampV
      );
      const auto belowBottom = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(-0.1), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto beyondTop = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), OneHalf<Float>(), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto between = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), Half<Float>(), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto rowCenter = image.sampleBilinear(
          Float4{static_cast<Float>(0.25), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );

      Assert::AreEqual(static_cast<Float>(3), x(top), static_cast<Float>(1e-6), L"v = 1 is the top row", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(3), x(nearTop), static_cast<Float>(1e-6), L"above the top row's center", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(3), x(justBelowTop), static_cast<Float>(1e-6), L"just below v = 1", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), x(bottom), static_cast<Float>(1e-6), L"v = 0 is the bottom row", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), x(nearBottom), static_cast<Float>(1e-6), L"below the bottom row's center", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), x(belowBottom), static_cast<Float>(1e-6), L"clamped below", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), x(beyondTop), static_cast<Float>(1e-6), L"clamped above", LINE_INFO());
      Assert::AreEqual(
          OneHalf<Float>(), x(between), static_cast<Float>(1e-5), L"rows 1 and 2 interpolate", LINE_INFO()
      );
      Assert::AreEqual(Two<Float>(), x(rowCenter), static_cast<Float>(1e-5), L"row 2's center", LINE_INFO());
    }

    TEST_METHOD(sampleBilinearClampVStillWrapsU) {
      HDRImage image{Size2{2, 4}};
      fillRowsAndColumns(image);

      const auto seam = image.sampleBilinear(
          Float4{Zero<Float>(), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto lastColumn = image.sampleBilinear(
          Float4{static_cast<Float>(0.75), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );
      const auto beyond = image.sampleBilinear(
          Float4{static_cast<Float>(1.25), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::ClampV
      );

      Assert::AreEqual(Half<Float>(), y(seam), static_cast<Float>(1e-5), L"last and first column blend", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(lastColumn), static_cast<Float>(1e-5), L"column 1's center", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(beyond), static_cast<Float>(1e-5), L"u = 1.25 is column 0", LINE_INFO());
      Assert::AreEqual(Two<Float>(), x(seam), static_cast<Float>(1e-5), L"row 2", LINE_INFO());
    }

    TEST_METHOD(sampleBilinearClampKeepsBothAxesAtTheEdges) {
      HDRImage image{Size2{2, 4}};
      fillRowsAndColumns(image);

      const auto left = image.sampleBilinear(
          Float4{Zero<Float>(), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::Clamp
      );
      const auto right = image.sampleBilinear(
          Float4{One<Float>(), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::Clamp
      );
      const auto farLeft = image.sampleBilinear(
          Float4{static_cast<Float>(-3), static_cast<Float>(0.625), Zero<Float>(), Zero<Float>()}, TextureWrap::Clamp
      );
      const auto topRight =
          image.sampleBilinear(Float4{One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()}, TextureWrap::Clamp);
      const auto between =
          image.sampleBilinear(Float4{Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>()}, TextureWrap::Clamp);

      Assert::AreEqual(Zero<Float>(), y(left), static_cast<Float>(1e-6), L"u = 0 is column 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(right), static_cast<Float>(1e-6), L"u = 1 is column 1", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(farLeft), static_cast<Float>(1e-6), L"clamped left", LINE_INFO());
      Assert::AreEqual(Two<Float>(), x(left), static_cast<Float>(1e-5), L"row 2", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), x(topRight), static_cast<Float>(1e-6), L"top row", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(topRight), static_cast<Float>(1e-6), L"last column", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(between), static_cast<Float>(1e-5), L"columns interpolate", LINE_INFO());
      Assert::AreEqual(OneHalf<Float>(), x(between), static_cast<Float>(1e-5), L"rows interpolate", LINE_INFO());
    }

    TEST_METHOD(sampleBilinearStaysWithinTheImageForAnyCoordinates) {
      HDRImage image{Size2{2, 4}};
      fillRowsAndColumns(image);
      const auto infinity = std::numeric_limits<Float>::infinity();
      const auto nan = std::numeric_limits<Float>::quiet_NaN();

      for (const auto wrap : {TextureWrap::Repeat, TextureWrap::ClampV, TextureWrap::Clamp}) {
        // Huge coordinates lose their fraction but still read texels of the image
        for (const auto coordinate : floatArray({1e30, -1e30, 3e9, -3e9})) {
          const auto sample = image.sampleBilinear(Float4{coordinate, coordinate, Zero<Float>(), Zero<Float>()}, wrap);
          Assert::IsTrue(x(sample) >= Zero<Float>() && x(sample) <= static_cast<Float>(3), L"a row", LINE_INFO());
          Assert::IsTrue(y(sample) >= Zero<Float>() && y(sample) <= One<Float>(), L"a column", LINE_INFO());
        }
        // NaN and infinite coordinates give no meaningful color, but must not read outside the image
        for (const auto coordinate : {nan, infinity, -infinity}) {
          (void)image.sampleBilinear(Float4{coordinate, coordinate, Zero<Float>(), Zero<Float>()}, wrap);
          (void)image.sampleBilinear(Float4{static_cast<Float>(0.25), coordinate, Zero<Float>(), Zero<Float>()}, wrap);
        }
      }
    }

    TEST_METHOD(getResolutionStableAfterBitmapConstruction) {
      Bitmap source{Size2{8, 4}};
      const HDRImage image{source};
      const auto res = image.getResolution();
      Assert::AreEqual(static_cast<Size2::ValueType>(8), x(res), L"width preserved",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(4), y(res), L"height preserved",
                       LINE_INFO());
    }

    TEST_METHOD(largeImageFromBitmapDoesNotCrash) {
      Bitmap source{Size2{32, 32}};
      for (ASizeT i = 0; i < source.getStride() * 32; ++i) {
        source[i] = static_cast<Bitmap::VectorType::ValueType>(i & 0xff);
      }
      const HDRImage image{source};
      const auto res = image.getResolution();
      Assert::AreEqual(static_cast<Size2::ValueType>(32), x(res), L"width 32", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(32), y(res), L"height 32", LINE_INFO());
    }

    // Fills the image with the texels that a function gives by column and row
    template <typename Texel>
    static void fill(HDRImage& image, const Texel& texel) {
      const auto width = x(image.getResolution());
      const auto height = y(image.getResolution());
      for (auto row = Zero<ASizeT>(); row < height; ++row) {
        for (auto column = Zero<ASizeT>(); column < width; ++column) {
          image[row * width + column] = texel(column, row);
        }
      }
    }

    static Float4 at(const double u, const double v) {
      return Float4(static_cast<Float>(u), static_cast<Float>(v), Zero<Float>(), Zero<Float>());
    }

    static Float4 footprintOf(const double u1, const double v1, const double u2, const double v2) {
      return Float4(static_cast<Float>(u1), static_cast<Float>(v1), static_cast<Float>(u2), static_cast<Float>(v2));
    }

    TEST_METHOD(mipLevelsAverageTheirParents) {
      HDRImage image{Size2{8, 4}};
      fill(image, [](const ASizeT column, const ASizeT row) {
        return Float4(
            static_cast<Float>(column * column), static_cast<Float>(row), static_cast<Float>(column + row), One<Float>()
        );
      });
      Assert::AreEqual(Zero<ASizeT>(), image.getMipLevelCount(), L"none before", LINE_INFO());
      image.buildMipLevels();
      Assert::AreEqual(static_cast<ASizeT>(3), image.getMipLevelCount(), L"4 x 2, 2 x 1 and 1 x 1", LINE_INFO());
      for (auto level = One<ASizeT>(); level <= image.getMipLevelCount(); ++level) {
        const auto parentSize = image.getMipResolution(level - One<ASizeT>());
        const auto size = image.getMipResolution(level);
        Assert::AreEqual(max(x(parentSize) / Two<ASizeT>(), One<ASizeT>()), x(size), L"width", LINE_INFO());
        Assert::AreEqual(max(y(parentSize) / Two<ASizeT>(), One<ASizeT>()), y(size), L"height", LINE_INFO());
        const auto* const parent = image.getMipData(level - One<ASizeT>());
        const auto* const texels = image.getMipData(level);
        for (auto row = Zero<ASizeT>(); row < y(size); ++row) {
          for (auto column = Zero<ASizeT>(); column < x(size); ++column) {
            const auto below = min(Two<ASizeT>() * row + One<ASizeT>(), y(parentSize) - One<ASizeT>());
            const auto* const upper = parent + 2 * row * x(parentSize) + 2 * column;
            const auto* const lower = parent + below * x(parentSize) + 2 * column;
            const auto mean = (upper[0] + upper[1] + lower[0] + lower[1]) / Float4(static_cast<Float>(4));
            const auto off = abs(texels[row * x(size) + column] - mean);
            Assert::IsTrue(allTrue(off < Float4(static_cast<Float>(1e-5))), L"the mean of its four", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(mipLevelsOfOddSizesKeepTheMean) {
      for (const auto &size : {Size2{7, 5}, Size2{1, 9}, Size2{13, 1}, Size2{33, 6}}) {
        HDRImage image{Size2{x(size), y(size)}};
        fill(image, [](const ASizeT column, const ASizeT row) {
          return Float4(
              static_cast<Float>((column * 7 + row * 5) % 11), static_cast<Float>(column), static_cast<Float>(row),
              One<Float>()
          );
        });
        image.buildMipLevels();
        const auto meanOf = [&](const ASizeT level) {
          const auto resolution = image.getMipResolution(level);
          const auto count = x(resolution) * y(resolution);
          auto sum = Zero<Float4>();
          for (auto i = Zero<ASizeT>(); i < count; ++i) {
            sum += image.getMipData(level)[i];
          }
          return sum / Float4(static_cast<Float>(count));
        };
        const auto mean = meanOf(Zero<ASizeT>());
        for (auto level = One<ASizeT>(); level <= image.getMipLevelCount(); ++level) {
          Assert::IsTrue(
              allTrue(abs(meanOf(level) - mean) < Float4(static_cast<Float>(1e-4))), L"the image's mean", LINE_INFO()
          );
        }
        const auto last = image.getMipResolution(image.getMipLevelCount());
        Assert::IsTrue(x(last) == 1 && y(last) == 1, L"down to one texel", LINE_INFO());
      }
    }

    TEST_METHOD(aFootprintWithinATexelSamplesThePoint) {
      const auto texel = [](const ASizeT column, const ASizeT row) {
        return Float4(static_cast<Float>((column + row) % 2));
      };
      HDRImage filtered{Size2{16, 16}};
      fill(filtered, texel);
      const auto wide = footprintOf(0.5, 0.0, 0.0, 0.5);
      const auto place = at(0.3, 0.7);
      Assert::AreEqual(
          x(filtered.sampleBilinear(place)), x(filtered.sampleFiltered(place, wide)), L"no mip levels", LINE_INFO()
      );
      filtered.buildMipLevels();
      for (const auto &footprint :
           {Zero<Float4>(), footprintOf(0.05, 0.0, 0.0, 0.06), footprintOf(0.04, 0.04, -0.04, 0.04)}) {
        Assert::AreEqual(
            x(filtered.sampleBilinear(place)), x(filtered.sampleFiltered(place, footprint)), L"at most a texel",
            LINE_INFO()
        );
      }
    }

    // The level by the footprint's width: a checkerboard of single texels is grey from two texels on, one of four by
    // four stays itself until its own squares are smaller than the footprint
    TEST_METHOD(theLevelFollowsTheFootprintsWidth) {
      HDRImage fine{Size2{64, 64}};
      fill(fine, [](const ASizeT column, const ASizeT row) {
        return Float4(static_cast<Float>((column + row) % 2));
      });
      fine.buildMipLevels();
      HDRImage coarse{Size2{64, 64}};
      fill(coarse, [](const ASizeT column, const ASizeT row) {
        return Float4(static_cast<Float>((column / 4 + row / 4) % 2));
      });
      coarse.buildMipLevels();
      const auto width = [](const double texels) { return footprintOf(texels / 64.0, 0.0, 0.0, texels / 64.0); };
      // the middle of a white square, and of a white texel in it
      const auto white = at(6.0 / 64.0, 2.0 / 64.0);
      const auto whiteTexel = at(1.5 / 64.0, 0.5 / 64.0);
      const auto assertAt = [&](const Float expected, const HDRImage &image, const Float4 &place, const double texels,
                                const wchar_t *message) {
        Assert::AreEqual(
            expected, x(image.sampleFiltered(place, width(texels))), static_cast<Float>(1e-4), message, LINE_INFO()
        );
      };
      assertAt(One<Float>(), fine, whiteTexel, 1.0, L"a texel wide");
      assertAt(static_cast<Float>(0.75), fine, whiteTexel, std::sqrt(2.0), L"halfway between the levels");
      assertAt(Half<Float>(), fine, whiteTexel, 2.0, L"two texels wide");
      assertAt(One<Float>(), coarse, white, 2.0, L"half a square wide");
      assertAt(Half<Float>(), coarse, white, 8.0, L"two squares wide");
      assertAt(Half<Float>(), coarse, white, 1000.0, L"wider than the image");
    }

    // A long footprint blurs along itself alone: stripes along it stay, those across it go, whichever way it lies and
    // however its two diameters are given
    TEST_METHOD(aLongFootprintKeepsTheDetailAcrossIt) {
      HDRImage stripes{Size2{64, 64}};
      fill(stripes, [](const ASizeT column, const ASizeT) { return Float4(static_cast<Float>(column / 4 % 2)); });
      stripes.buildMipLevels();
      const auto white = at(6.0 / 64.0, 0.4);
      const auto along = stripes.sampleFiltered(white, footprintOf(1.0 / 64.0, 0.0, 0.0, 16.0 / 64.0));
      Assert::AreEqual(One<Float>(), x(along), static_cast<Float>(1e-4), L"along the stripes", LINE_INFO());
      const auto across = stripes.sampleFiltered(white, footprintOf(16.0 / 64.0, 0.0, 0.0, 1.0 / 64.0));
      Assert::AreEqual(Half<Float>(), x(across), static_cast<Float>(0.02), L"across them", LINE_INFO());
      // the same ellipse by two conjugate diameters that aren't its axes (45 degrees on each)
      const auto root = std::sqrt(0.5);
      const auto conjugate =
          stripes.sampleFiltered(white, footprintOf(root / 64.0, 16.0 * root / 64.0, -root / 64.0, 16.0 * root / 64.0));
      Assert::AreEqual(x(along), x(conjugate), static_cast<Float>(1e-3), L"by other diameters", LINE_INFO());
    }

    // Longer than MaxAnisotropy lookups reach: still a mean of texels; coordinates or footprints that are no numbers
    // read nothing outside the image
    TEST_METHOD(anyFootprintStaysWithinTheImagesValues) {
      HDRImage image{Size2{33, 17}};
      fill(image, [](const ASizeT column, const ASizeT row) { return Float4(static_cast<Float>((column * row) % 2)); });
      image.buildMipLevels();
      constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
      constexpr auto infinity = std::numeric_limits<double>::infinity();
      for (const auto wrap : {TextureWrap::Repeat, TextureWrap::ClampV, TextureWrap::Clamp}) {
        for (const auto &footprint :
             {footprintOf(3.0, 0.0, 0.0, 0.001), footprintOf(0.01, 5.0, 0.02, -5.0), footprintOf(1e20, 0.0, 0.0, 1e-20),
              footprintOf(infinity, 0.0, 0.0, 1.0)}) {
          const auto value = x(image.sampleFiltered(at(0.37, 0.61), footprint, wrap));
          Assert::IsTrue(
              value >= static_cast<Float>(-1e-5) && value <= static_cast<Float>(1.00001), L"a mean", LINE_INFO()
          );
        }
        (void)image.sampleFiltered(at(0.37, 0.61), footprintOf(nan, nan, nan, nan), wrap);
        (void)image.sampleFiltered(at(nan, infinity), footprintOf(0.2, 0.0, 0.0, 0.2), wrap);
      }
    }
  };
}
