#include "raytracing_tests.h"

#include "TempFile.h"

#include <tinyexr.h>

#include <string>

namespace raytracer::test {
  namespace {
    // Parses the header of an EXR file with tinyexr; free it with FreeEXRHeader
    [[nodiscard]] bool parseHeader(const std::string& filename, EXRHeader& header) {
      InitEXRHeader(&header);
      EXRVersion version{};
      const char* error = nullptr;
      const auto parsed = ParseEXRVersionFromFile(&version, filename.c_str()) == TINYEXR_SUCCESS
                          && ParseEXRHeaderFromFile(&header, &version, filename.c_str(), &error) == TINYEXR_SUCCESS;
      FreeEXRErrorMessage(error);
      return parsed;
    }

    // The channels' names and pixel types ("<name>:<type> " each; half 1, float 2)
    [[nodiscard]] std::string channelsOf(const EXRHeader& header) {
      std::string channels;
      for (int c = 0; c < header.num_channels; ++c) {
        channels += std::string{header.channels[c].name} + ":" + std::to_string(header.pixel_types[c]) + " ";
      }
      return channels;
    }
  }

  TEST_CLASS(SaveEXRTest) {
  public:
    TEST_METHOD(writesZipCompressedChannelsOfTheImageSize) {
      TempFile temp{".exr"};
      const HDRImage image{Size2{5, 3}};
      Assert::IsTrue(image.saveAsEXR(temp.str()), L"saveAsEXR succeeds", LINE_INFO());
      EXRHeader header;
      Assert::IsTrue(parseHeader(temp.str(), header), L"tinyexr parses the header", LINE_INFO());
      const auto compression = header.compression_type;
      const auto tiled = header.tiled;
      const auto window = header.data_window;
      const auto channels = channelsOf(header);
      FreeEXRHeader(&header);
      Assert::AreEqual(TINYEXR_COMPRESSIONTYPE_ZIP, compression, L"ZIP", LINE_INFO());
      Assert::AreEqual(0, tiled, L"scanlines", LINE_INFO());
      Assert::AreEqual(0, window.min_x, L"data window", LINE_INFO());
      Assert::AreEqual(0, window.min_y, L"data window", LINE_INFO());
      Assert::AreEqual(4, window.max_x, L"data window", LINE_INFO());
      Assert::AreEqual(2, window.max_y, L"data window", LINE_INFO());
      Assert::AreEqual(std::string{"B:1 G:1 R:1 "}, channels, L"half channels B, G, R by default", LINE_INFO());
    }

    TEST_METHOD(writesFloatChannelsWhenAsked) {
      TempFile temp{".exr"};
      const HDRImage image{Size2{2, 2}};
      Assert::IsTrue(image.saveAsEXR(temp.str(), EXRPixelType::Float), L"saveAsEXR succeeds", LINE_INFO());
      EXRHeader header;
      Assert::IsTrue(parseHeader(temp.str(), header), L"tinyexr parses the header", LINE_INFO());
      const auto channels = channelsOf(header);
      FreeEXRHeader(&header);
      Assert::AreEqual(std::string{"B:2 G:2 R:2 "}, channels, L"float channels B, G, R", LINE_INFO());
    }

    TEST_METHOD(failsForAnUnwritablePath) {
      const HDRImage image{Size2{1, 1}};
      Assert::IsFalse(image.saveAsEXR("this_directory_should_not_exist_xyzzy/image.exr"), L"no directory",
                      LINE_INFO());
    }
  };
}
