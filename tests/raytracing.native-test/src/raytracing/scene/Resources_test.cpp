#include "raytracing_tests.h"

#include <raytracing/scene/Resources.h>

#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>

namespace raytracer::test {
  namespace {
    // A directory of its own in the temp directory with a textures folder, the working directory while it lives (as
    // data/ is the app's); removed with what it holds
    struct TextureDirectory {
      std::filesystem::path previous = std::filesystem::current_path();
      std::filesystem::path path;

      TextureDirectory() {
        path = std::filesystem::temp_directory_path()
               / ("raytracing_test_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::create_directories(path / "textures");
        std::filesystem::current_path(path);
      }
      ~TextureDirectory() {
        std::error_code ec;
        std::filesystem::current_path(previous, ec);
        std::filesystem::remove_all(path, ec);
      }
      TextureDirectory(const TextureDirectory&) = delete;
      TextureDirectory& operator=(const TextureDirectory&) = delete;
    };

    // A 2 x 1 PFM (little-endian): an infinite red, a NaN green and a negative blue in the first texel, (3, 2, 1) in
    // the second
    void writeLinearTexture(const std::string& name) {
      std::ofstream out("textures/" + name, std::ios::binary | std::ios::trunc);
      out << "PF\n2 1\n-1.0\n";
      for (const auto value : {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN(), -1.0f,
                               3.0f, 2.0f, 1.0f}) {
        const auto bits = std::bit_cast<std::uint32_t>(value);
        out.write(reinterpret_cast<const char*>(&bits), sizeof(bits));
      }
    }

    // A 1 x 1 PPM of the byte value in every channel
    void writePPM(const std::string& name, const unsigned char value) {
      std::ofstream out("textures/" + name, std::ios::binary | std::ios::trunc);
      out << "P6\n1 1\n255\n";
      const unsigned char texel[]{value, value, value};
      out.write(reinterpret_cast<const char*>(texel), sizeof(texel));
    }
  }

  TEST_CLASS(ResourcesTest) {
  public:
    TEST_METHOD(sceneLinearTexturesLoadByTheirExtensionClamped) {
      const TextureDirectory directory;
      writeLinearTexture("sky.pfm");
      Resources resources;
      const auto* const image = resources.getTexture("sky.pfm");
      Assert::IsNotNull(image, L"loaded", LINE_INFO());
      Assert::AreEqual(2, static_cast<int>(x(image->getResolution())), L"width", LINE_INFO());
      Assert::IsTrue(
          allTrue(zeroW((*image)[0]) == Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), Zero<Float>())),
          L"the infinity at the largest finite channel, NaN and negative at 0", LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(
              zeroW((*image)[1]) == Float4(static_cast<Float>(3), Two<Float>(), One<Float>(), Zero<Float>())
          ),
          L"as it is", LINE_INFO()
      );
      Assert::IsTrue(image == resources.getLinearTexture("sky.pfm"), L"linear either way, loaded once", LINE_INFO());
      Assert::IsNull(resources.getTexture("missing.hdr"), L"none where it doesn't load", LINE_INFO());
      Assert::IsNull(resources.getTexture("sky"), L"no .ppm of the name", LINE_INFO());
    }

    TEST_METHOD(ppmTexturesLoadWithOrWithoutTheirExtension) {
      const TextureDirectory directory;
      writePPM("grey.ppm", 128);
      Resources resources;
      const auto* const decoded = resources.getTexture("grey");
      const auto* const linear = resources.getLinearTexture("grey");
      Assert::IsNotNull(decoded, L"without the extension", LINE_INFO());
      Assert::IsNotNull(linear, L"linear", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(128.0 / 255.0), x((*linear)[0]), static_cast<Float>(1e-6), L"as it is",
                       LINE_INFO());
      Assert::IsTrue(x((*decoded)[0]) < static_cast<Float>(0.25), L"decoded from sRGB", LINE_INFO());
      Assert::IsTrue(decoded == resources.getTexture("grey.ppm"), L"with it, loaded once", LINE_INFO());
      Assert::IsTrue(decoded == resources.getTexture("grey.PPM"), L"in any case", LINE_INFO());
      Assert::IsTrue(linear == resources.getLinearTexture("grey.ppm"), L"linear with it", LINE_INFO());
    }
  };
}
