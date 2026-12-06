#include "raytracing_tests.h"

#include "TempFile.h"

#include <tinyexr.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace raytracer::test {
  namespace {
    // Writes channels of 32-bit floats as tinyexr writes them for other programs: one plane per channel, the top row
    // first, ZIP compressed
    void writeEXR(const std::filesystem::path& path, const int width, const int height,
                  const std::vector<std::string>& names, std::vector<std::vector<float>> planes) {
      const auto count = names.size();
      std::vector<EXRChannelInfo> channels(count);
      std::vector<float*> pointers(count);
      for (std::size_t c = 0; c < count; ++c) {
        names[c].copy(channels[c].name, sizeof(channels[c].name) - 1);
        pointers[c] = planes[c].data();
      }
      std::vector<int> types(count, TINYEXR_PIXELTYPE_FLOAT);

      EXRHeader header;
      InitEXRHeader(&header);
      header.compression_type = TINYEXR_COMPRESSIONTYPE_ZIP;
      header.num_channels = static_cast<int>(count);
      header.channels = channels.data();
      header.pixel_types = types.data();
      header.requested_pixel_types = types.data();

      EXRImage image;
      InitEXRImage(&image);
      image.num_channels = static_cast<int>(count);
      image.images = reinterpret_cast<unsigned char**>(pointers.data());
      image.width = width;
      image.height = height;

      const char* error = nullptr;
      const auto result = SaveEXRImageToFile(&image, &header, path.string().c_str(), &error);
      FreeEXRErrorMessage(error);
      Assert::AreEqual(TINYEXR_SUCCESS, result, L"tinyexr writes the file", LINE_INFO());
    }

    void assertTexel(const Float4& expected, const Float4& actual, const wchar_t* message) {
      Assert::AreEqual(x(expected), x(actual), message, LINE_INFO());
      Assert::AreEqual(y(expected), y(actual), message, LINE_INFO());
      Assert::AreEqual(z(expected), z(actual), message, LINE_INFO());
      Assert::AreEqual(w(expected), w(actual), message, LINE_INFO());
    }

    [[nodiscard]] Float4 texel(const int r, const int g, const int b) {
      return Float4{static_cast<Float>(r), static_cast<Float>(g), static_cast<Float>(b), Zero<Float>()};
    }
  }

  TEST_CLASS(LoadEXRTest) {
  public:
    TEST_METHOD(readsTheChannelsByNameAndTheTopRowFirst) {
      // the channels sorted by name as the format keeps them (B, G, R); the file's top row first, HDRImage's bottom
      // row first. 2 x 2 pixels: top row (1, 2, 3), (4, 5, 6), bottom row (7, 8, 9), (10, 11, 12)
      TempFile temp{".exr"};
      writeEXR(temp.path, 2, 2, {"B", "G", "R"},
               {{3.0f, 6.0f, 9.0f, 12.0f}, {2.0f, 5.0f, 8.0f, 11.0f}, {1.0f, 4.0f, 7.0f, 10.0f}});
      const auto loaded = HDRImage::loadEXR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadEXR succeeds", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(2), x(loaded->getResolution()), L"width", LINE_INFO());
      Assert::AreEqual(static_cast<Size2::ValueType>(2), y(loaded->getResolution()), L"height", LINE_INFO());
      assertTexel(texel(7, 8, 9), (*loaded)[0], L"bottom left");
      assertTexel(texel(10, 11, 12), (*loaded)[1], L"bottom right");
      assertTexel(texel(1, 2, 3), (*loaded)[2], L"top left");
      assertTexel(texel(4, 5, 6), (*loaded)[3], L"top right");
    }

    TEST_METHOD(ignoresTheAlphaChannel) {
      TempFile temp{".exr"};
      writeEXR(temp.path, 1, 1, {"A", "B", "G", "R"}, {{0.5f}, {3.0f}, {2.0f}, {1.0f}});
      const auto loaded = HDRImage::loadEXR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadEXR succeeds", LINE_INFO());
      assertTexel(texel(1, 2, 3), (*loaded)[0], L"w is 0");
    }

    TEST_METHOD(spreadsOneChannelOverTheThree) {
      TempFile temp{".exr"};
      writeEXR(temp.path, 2, 1, {"Y"}, {{0.25f, 8.0f}});
      const auto loaded = HDRImage::loadEXR(temp.str());
      Assert::IsNotNull(loaded.get(), L"loadEXR succeeds", LINE_INFO());
      assertTexel(zeroW(Float4(static_cast<Float>(0.25))), (*loaded)[0], L"first pixel");
      assertTexel(zeroW(Float4(static_cast<Float>(8))), (*loaded)[1], L"second pixel");
    }

    TEST_METHOD(rejectsBrokenFiles) {
      TempFile temp{".exr"};
      {
        std::ofstream out(temp.path, std::ios::binary | std::ios::trunc);
        out << "PF\n1 1\n-1.0\n";
      }
      Assert::IsNull(HDRImage::loadEXR(temp.str()).get(), L"no EXR file", LINE_INFO());

      std::vector<float> plane(64 * 64);
      for (std::size_t i = 0; i < plane.size(); ++i) {
        plane[i] = static_cast<float>(i);
      }
      writeEXR(temp.path, 64, 64, {"B", "G", "R"}, {plane, plane, plane});
      std::filesystem::resize_file(temp.path, std::filesystem::file_size(temp.path) / 2);
      Assert::IsNull(HDRImage::loadEXR(temp.str()).get(), L"truncated", LINE_INFO());

      writeEXR(temp.path, 1, 1, {"B", "G"}, {{1.0f}, {2.0f}});
      Assert::IsNull(HDRImage::loadEXR(temp.str()).get(), L"no red channel", LINE_INFO());

      Assert::IsNull(HDRImage::loadEXR("this_file_should_not_exist_xyzzy.exr").get(), L"missing file", LINE_INFO());
    }
  };
}
