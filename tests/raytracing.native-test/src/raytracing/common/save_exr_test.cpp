#include "raytracing_tests.h"

#include "TempFile.h"

#include <raytracing/shading/spectral/wavelengths.h>
#include <tinyexr.h>

#include <cstddef>
#include <string>
#include <vector>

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

    // The value of the header's string attribute of the name; "<none>" without, "<type>" for one of another type
    [[nodiscard]] std::string stringAttribute(const EXRHeader& header, const std::string& name) {
      for (int a = 0; a < header.num_custom_attributes; ++a) {
        const auto& attribute = header.custom_attributes[a];
        if (name == attribute.name) {
          if (std::string{attribute.type} != "string") {
            return "<" + std::string{attribute.type} + ">";
          }
          return {reinterpret_cast<const char*>(attribute.value), static_cast<std::size_t>(attribute.size)};
        }
      }
      return "<none>";
    }

    // The planes of an EXR file's channels as 32-bit floats, the top row first, in the header's order of channels
    [[nodiscard]] std::vector<std::vector<float>> loadPlanes(const std::string& filename, int& width, int& height) {
      EXRHeader header;
      Assert::IsTrue(parseHeader(filename, header), L"tinyexr parses the header", LINE_INFO());
      for (int c = 0; c < header.num_channels; ++c) {
        header.requested_pixel_types[c] = TINYEXR_PIXELTYPE_FLOAT;
      }
      EXRImage image;
      InitEXRImage(&image);
      const char* error = nullptr;
      const auto loaded = LoadEXRImageFromFile(&image, &header, filename.c_str(), &error);
      FreeEXRErrorMessage(error);
      Assert::AreEqual(TINYEXR_SUCCESS, loaded, L"tinyexr reads the image", LINE_INFO());
      width = image.width;
      height = image.height;
      std::vector<std::vector<float>> planes;
      for (int c = 0; c < image.num_channels; ++c) {
        const auto* const plane = reinterpret_cast<const float*>(image.images[c]);
        planes.emplace_back(plane, plane + static_cast<std::ptrdiff_t>(width) * height);
      }
      FreeEXRImage(&image);
      FreeEXRHeader(&header);
      return planes;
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

    TEST_METHOD(writesSpectraInTheSpectralLayoutBesideTheRGBImage) {
      // Fichet, Pacanowski and Wilkie 2021: an emissive image's S0 layer, a channel per bin named by its middle in nm,
      // the layout's version and the radiometric units, and R, G and B for other viewers; all 32-bit floats
      TempFile temp{".exr"};
      const SpectralImage spectra{Size2{3, 2}};
      const HDRImage rgb{Size2{3, 2}};
      Assert::IsTrue(spectra.saveAsEXR(rgb, temp.str()), L"saveAsEXR succeeds", LINE_INFO());
      EXRHeader header;
      Assert::IsTrue(parseHeader(temp.str(), header), L"tinyexr parses the header", LINE_INFO());
      const auto channels = channelsOf(header);
      const auto version = stringAttribute(header, "spectralLayoutVersion");
      const auto units = stringAttribute(header, "emissiveUnits");
      const auto compression = header.compression_type;
      FreeEXRHeader(&header);
      Assert::AreEqual(
          std::string{"B:2 G:2 R:2 S0.405nm:2 S0.455nm:2 S0.505nm:2 S0.555nm:2 S0.605nm:2 S0.655nm:2 S0.705nm:2 "
                      "S0.755nm:2 "},
          channels, L"RGB and the bins, sorted by name", LINE_INFO()
      );
      Assert::AreEqual(std::string{"1.0"}, version, L"the layout's version", LINE_INFO());
      Assert::AreEqual(std::string{"W.m^-2.sr^-1"}, units, L"radiance", LINE_INFO());
      Assert::AreEqual(TINYEXR_COMPRESSIONTYPE_ZIP, compression, L"ZIP", LINE_INFO());
    }

    TEST_METHOD(spectralBinsAreRadiancePerNanometreOfTheImagesLuminance) {
      // the bins per the integral of y-bar over 380 to 780 nm (106.86 nm in the CIE 1931 table), so that the layout's
      // conversion (the integral of the spectrum times y-bar) gives a flat spectrum of 1 the luminance 1; the top row
      // first, R, G and B the image's
      TempFile temp{".exr"};
      SpectralImage spectra{Size2{2, 2}};
      spectra[0] = One<Float8>();
      // 380, 430, ..., 730
      spectra[3] = spectral::wavelengthsAt(spectral::LAMBDA_MIN);
      HDRImage rgb{Size2{2, 2}};
      rgb[0] = Float4(One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>());
      Assert::IsTrue(spectra.saveAsEXR(rgb, temp.str()), L"saveAsEXR succeeds", LINE_INFO());
      auto width = 0;
      auto height = 0;
      const auto planes = loadPlanes(temp.str(), width, height);
      Assert::AreEqual(2, width, L"width", LINE_INFO());
      Assert::AreEqual(2, height, L"height", LINE_INFO());
      Assert::AreEqual(static_cast<std::size_t>(11), planes.size(), L"channels", LINE_INFO());
      // the image's pixel 0 (bottom left) is the file's 2, its pixel 3 (top right) the file's 1
      Assert::AreEqual(3.0f, planes[0][2], L"B", LINE_INFO());
      Assert::AreEqual(2.0f, planes[1][2], L"G", LINE_INFO());
      Assert::AreEqual(1.0f, planes[2][2], L"R", LINE_INFO());
      constexpr auto YBarIntegral = 106.857f;
      for (std::size_t bin = 0; bin < 8; ++bin) {
        Assert::AreEqual(YBarIntegral, 1.0f / planes[3 + bin][2], 0.01f, L"a flat 1", LINE_INFO());
        const auto expected = 380.0f + 50.0f * static_cast<float>(bin);
        Assert::AreEqual(expected, planes[3 + bin][1] * YBarIntegral, 0.001f * expected, L"each bin its own", LINE_INFO());
        Assert::AreEqual(0.0f, planes[3 + bin][0], L"others black", LINE_INFO());
      }
    }

    TEST_METHOD(spectraOfAnotherSizeThanTheImageArentSaved) {
      TempFile temp{".exr"};
      const SpectralImage spectra{Size2{2, 2}};
      const HDRImage rgb{Size2{2, 1}};
      Assert::IsFalse(spectra.saveAsEXR(rgb, temp.str()), L"different sizes", LINE_INFO());
    }

    TEST_METHOD(failsForAnUnwritablePath) {
      const HDRImage image{Size2{1, 1}};
      Assert::IsFalse(image.saveAsEXR("this_directory_should_not_exist_xyzzy/image.exr"), L"no directory",
                      LINE_INFO());
    }
  };
}
