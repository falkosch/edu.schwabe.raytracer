#include "raytracing_tests.h"

#include <raytracing/scene/Resources.h>

#include "../common/write_flat_jpeg.h"

#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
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

    TEST_METHOD(codedImagesLoadByTheirExtension) {
      const TextureDirectory directory;
      // one texel of the byte value 128 in every channel
      Bitmap bitmap{Size2{1, 1}};
      for (ASizeT i = 0; i < bitmap.getStride(); ++i) {
        bitmap[i] = static_cast<Bitmap::VectorType::ValueType>(128);
      }
      Assert::IsTrue(bitmap.saveAsPNG("textures/grey.png"), L"written", LINE_INFO());
      Resources resources;
      const auto* const decoded = resources.getTexture("grey.png");
      const auto* const linear = resources.getLinearTexture("grey.PNG");
      Assert::IsNotNull(decoded, L"a .png", LINE_INFO());
      Assert::IsNotNull(linear, L"linear, in any case", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(128.0 / 255.0), x((*linear)[0]), static_cast<Float>(1e-6), L"as it is",
                       LINE_INFO());
      Assert::IsTrue(x((*decoded)[0]) < static_cast<Float>(0.25), L"decoded from sRGB", LINE_INFO());
      Assert::IsTrue(decoded == resources.getTexture("grey.png"), L"loaded once", LINE_INFO());
      Assert::IsNull(resources.getTexture("missing.jpg"), L"none where it doesn't load", LINE_INFO());

      writeFlatJpeg("textures/flat.jpg");
      writeFlatJpeg("textures/flat.JPEG");
      const auto* const jpeg = resources.getLinearTexture("flat.jpg");
      Assert::IsNotNull(jpeg, L"a .jpg", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(200.0 / 255.0), x((*jpeg)[0]), static_cast<Float>(0.02), L"its red",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(50.0 / 255.0), z((*jpeg)[0]), static_cast<Float>(0.02), L"its blue",
                       LINE_INFO());
      Assert::IsNotNull(resources.getTexture("flat.JPEG"), L"a .jpeg, in any case", LINE_INFO());
      Assert::IsNull(resources.getTexture("grey"), L"no .ppm of the name", LINE_INFO());
    }

    TEST_METHOD(objMeshesLoadByTheirExtension) {
      const TextureDirectory directory;
      std::filesystem::create_directories("meshes");
      {
        std::ofstream obj("meshes/square.obj");
        obj << "mtllib square.mtl\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nusemtl paint\nf 1 2 3 4\n";
        std::ofstream mtl("meshes/square.mtl");
        mtl << "newmtl paint\nKd 1 0 0\n";
        std::ofstream off("meshes/square.off");
        off << "OFF\n3 1 0\n-1 -1 0\n1 -1 0\n1 1 0\n3 0 1 2\n";
      }
      Resources resources;
      const auto* const obj = resources.getMesh("square.obj");
      Assert::IsNotNull(obj, L"the OBJ file", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, obj->getFaceCount(), L"its square as two facets", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, obj->getMaterials().size(), L"with its library's material", LINE_INFO());
      Assert::IsTrue(obj == resources.getMesh("square.obj"), L"loaded once", LINE_INFO());
      const auto* const off = resources.getMesh("square");
      Assert::AreEqual(ASizeT{1}, off->getFaceCount(), L"the OFF file of the same name is another mesh", LINE_INFO());
      Assert::IsTrue(off->getMaterials().empty(), L"without materials", LINE_INFO());
      Assert::AreEqual(ASizeT{0}, resources.getMesh("missing.obj")->getFaceCount(), L"no file, no faces", LINE_INFO());
    }

    // What a scene fetched stays while that scene or the one after it is the current one: the first build of the
    // second scene after it lets it go. Builds without another scene (edits) release nothing
    TEST_METHOD(releasesWhatTheLastTwoScenesDontUse) {
      const TextureDirectory directory;
      std::filesystem::create_directories("meshes");
      for (const auto* name : {"a", "b", "c"}) {
        std::ofstream off(std::string{"meshes/"} + name + ".off");
        off << "OFF\n3 1 0\n-1 -1 0\n1 -1 0\n1 1 0\n3 0 1 2\n";
        writePPM(std::string{name} + ".ppm", 128);
      }
      Resources resources;
      const auto builtIn = resources.counts();
      // a scene's build: what it fetches between startBuild and finishBuild
      const auto build = [&](const std::initializer_list<const char*> names, const bool anotherScene) {
        if (anotherScene) {
          resources.beginScene();
        }
        resources.startBuild();
        for (const auto* name : names) {
          Assert::AreEqual(ASizeT{1}, resources.getMesh(name)->getFaceCount(), L"its mesh", LINE_INFO());
          Assert::IsNotNull(resources.getTexture(name), L"its texture", LINE_INFO());
        }
        resources.finishBuild();
        return resources.counts();
      };
      const auto held = [&](const ASizeT files) {
        return Resources::Counts{builtIn.meshes + files, files, 0, 0};
      };
      Assert::IsTrue(build({"a"}, true) == held(1), L"the first scene's", LINE_INFO());
      const auto* const first = resources.getMesh("a");
      Assert::IsTrue(build({"b"}, true) == held(2), L"the scene before stays", LINE_INFO());
      Assert::IsTrue(build({"b"}, false) == held(2), L"an edit's build releases nothing", LINE_INFO());
      Assert::IsTrue(build({"a"}, true) == held(2), L"back to the first", LINE_INFO());
      Assert::IsTrue(first == resources.getMesh("a"), L"not loaded again", LINE_INFO());
      Assert::IsTrue(build({"c"}, true) == held(2), L"the second scene's are gone", LINE_INFO());
      Assert::IsTrue(build({"c"}, true) == held(1), L"a reload: the first scene's too", LINE_INFO());
      Assert::IsTrue(build({}, true) == held(1), L"an empty scene keeps the one before", LINE_INFO());
      Assert::IsTrue(build({}, true) == held(0), L"and then nothing but the built-in meshes", LINE_INFO());
      Assert::IsTrue(resources.getMesh("cube")->getFaceCount() > ASizeT{0}, L"which stay", LINE_INFO());
    }

    // A mesh that didn't load stays an empty mesh for its scene, and is tried again by the build after the next
    // scene began (a reload after the file was fixed)
    TEST_METHOD(triesFailedLoadsAgainWithTheNextScene) {
      const TextureDirectory directory;
      std::filesystem::create_directories("meshes");
      Resources resources;
      resources.beginScene();
      resources.startBuild();
      Assert::AreEqual(ASizeT{0}, resources.getMesh("late")->getFaceCount(), L"no file yet", LINE_INFO());
      Assert::IsNull(resources.getTexture("late"), L"nor its texture", LINE_INFO());
      resources.finishBuild();
      Assert::IsFalse(resources.retriesLoads(), L"not within its scene", LINE_INFO());
      {
        std::ofstream off("meshes/late.off");
        off << "OFF\n3 1 0\n-1 -1 0\n1 -1 0\n1 1 0\n3 0 1 2\n";
      }
      writePPM("late.ppm", 128);
      Assert::AreEqual(ASizeT{0}, resources.getMesh("late")->getFaceCount(), L"kept as it was", LINE_INFO());
      Assert::IsNull(resources.getTexture("late"), L"the texture too", LINE_INFO());
      resources.beginScene();
      Assert::IsTrue(resources.retriesLoads(), L"a build is due", LINE_INFO());
      resources.startBuild();
      Assert::AreEqual(ASizeT{1}, resources.getMesh("late")->getFaceCount(), L"tried again", LINE_INFO());
      Assert::IsNotNull(resources.getTexture("late"), L"as the texture", LINE_INFO());
      resources.finishBuild();
      resources.beginScene();
      Assert::IsFalse(resources.retriesLoads(), L"nothing failed", LINE_INFO());
    }
  };
}
