#include "raytracing_tests.h"

#include <raytracing/scene/Resources.h>

#include "../common/rgba_png.h"
#include "../common/write_flat_jpeg.h"
#include "../geometry/forms/meshes/gltf/GltfData.h"

#include <array>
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
    // A PNG of 2 x 1 texels (24 bits: no alpha) of the red, green and blue each
    void writePNG(const std::string& name, const std::array<unsigned char, 3>& left,
                  const std::array<unsigned char, 3>& right) {
      Bitmap bitmap{Size2{2, 1}};
      for (ASizeT i = 0; i < bitmap.getStride(); ++i) {
        bitmap[i] = static_cast<Bitmap::VectorType::ValueType>(0);
      }
      // blue, green, red
      for (ASizeT channel = 0; channel < 3; ++channel) {
        bitmap[channel] = static_cast<Bitmap::VectorType::ValueType>(left[2 - channel]);
        bitmap[3 + channel] = static_cast<Bitmap::VectorType::ValueType>(right[2 - channel]);
      }
      Assert::IsTrue(bitmap.saveAsPNG("textures/" + name), L"written", LINE_INFO());
    }

    constexpr std::array<unsigned char, 3> Black{0, 0, 0};
    constexpr std::array<unsigned char, 3> White{255, 255, 255};

    // A square of two facets with texture coordinates (u along x, v along y) in the material "leaf", which the
    // library's statements describe
    void writeLeafMesh(const std::string& name, const std::string& statements) {
      std::filesystem::create_directories("meshes");
      std::ofstream obj("meshes/" + name + ".obj");
      obj << "mtllib " << name << ".mtl\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
             "usemtl leaf\nf 1/1 2/2 3/3 4/4\n";
      std::ofstream mtl("meshes/" + name + ".mtl");
      mtl << "newmtl leaf\nKd 0 1 0\n" << statements;
    }

    Float4 uv(const double u, const double v = 0.5) {
      return Float4(static_cast<Float>(u), static_cast<Float>(v), Zero<Float>(), Zero<Float>());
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

    TEST_METHOD(objMeshesTakeTheCutoutsOfTheirMaterialsOpacityImages) {
      const TextureDirectory directory;
      writePNG("leaf_mask.png", Black, White);
      writeLeafMesh("leaf", "map_d some/folder\\leaf_mask.png\n");
      Resources resources;
      auto* const mesh = resources.getMesh("leaf.obj");
      Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"the square", LINE_INFO());
      Assert::AreEqual(std::string("some/folder\\leaf_mask.png"), mesh->getMaterials()[0].opacityTexture,
                       L"as the library names it", LINE_INFO());
      const auto* const mask = mesh->getCutout(1);
      Assert::IsNotNull(mask, L"the image of data/textures, by its name without the folders", LINE_INFO());
      // no alpha: by the luminance
      Assert::IsFalse(mask->covers(uv(0.25)), L"black is cut out", LINE_INFO());
      Assert::IsTrue(mask->covers(uv(0.75)), L"white is there", LINE_INFO());
      Assert::IsNull(mesh->getNormalMap(1), L"no normal map", LINE_INFO());

      // the rays find the right half alone
      const auto downAt = [](const double x) {
        return RayCast{
            Ray{Float4{static_cast<Float>(x), static_cast<Float>(0.1), static_cast<Float>(5), One<Float>()},
                -OneZ<Float4>()},
            Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
        };
      };
      FacetIntersection hit{};
      Assert::AreEqual(static_cast<Float>(100), mesh->findNearestIntersection(downAt(-0.25), nullptr, hit),
                       static_cast<Float>(1e-4), L"through the left half", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(100), mesh->findAnyIntersection(downAt(-0.25), nullptr, hit),
                       static_cast<Float>(1e-4), L"any hit too", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), mesh->findNearestIntersection(downAt(0.25), nullptr, hit),
                       static_cast<Float>(1e-4), L"the right half", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), mesh->findAnyIntersection(downAt(0.25), nullptr, hit),
                       static_cast<Float>(1e-4), L"any hit too", LINE_INFO());
    }

    TEST_METHOD(objMeshesTakeTheOpacityFromTheChannelTheLibraryNames) {
      const TextureDirectory directory;
      // cyan and red: both bright enough, the left one without red, the right one without green and blue
      writePNG("packed.png", {0, 255, 255}, {255, 0, 0});
      writeLeafMesh("bright", "map_d packed.png\n");
      writeLeafMesh("red", "map_d -imfchan r packed.png\n");
      writeLeafMesh("green", "map_d -imfchan g packed.png\n");
      writeLeafMesh("blue", "map_d -imfchan b packed.png\n");
      Resources resources;
      const auto* const luminance = resources.getMesh("bright.obj")->getCutout(1);
      Assert::IsNotNull(luminance, L"red alone is darker than a half", LINE_INFO());
      Assert::IsTrue(luminance->covers(uv(0.25)), L"cyan is bright", LINE_INFO());
      Assert::IsFalse(luminance->covers(uv(0.75)), L"red is dark", LINE_INFO());
      const auto* const red = resources.getMesh("red.obj")->getCutout(1);
      Assert::IsNotNull(red, L"by the red", LINE_INFO());
      Assert::IsFalse(red->covers(uv(0.25)), L"no red in cyan", LINE_INFO());
      Assert::IsTrue(red->covers(uv(0.75)), L"red", LINE_INFO());
      for (const auto* const name : {"green.obj", "blue.obj"}) {
        const auto* const mask = resources.getMesh(name)->getCutout(1);
        Assert::IsNotNull(mask, L"by the green or the blue", LINE_INFO());
        Assert::IsTrue(mask->covers(uv(0.25)), L"cyan has it", LINE_INFO());
        Assert::IsFalse(mask->covers(uv(0.75)), L"red has none", LINE_INFO());
      }
    }

    TEST_METHOD(objMeshesTakeNoCutoutOfAnOpaqueOrMissingImage) {
      const TextureDirectory directory;
      writePNG("opaque.png", White, {200, 200, 200});
      writeLeafMesh("opaque", "map_d opaque.png\n");
      writeLeafMesh("missing", "map_d no_such_image.png\nmap_Bump no_such_normals.png\n");
      writeLeafMesh("other", "map_d mask.ppm\nnorm normals.tga\n");
      writeLeafMesh("plain", "");
      Resources resources;
      const auto* const opaque = resources.getMesh("opaque.obj");
      Assert::AreEqual(ASizeT{2}, opaque->getFaceCount(), L"loads", LINE_INFO());
      Assert::IsNull(opaque->getCutout(1), L"an image that cuts nothing out is no mask", LINE_INFO());

      const auto* const missing = resources.getMesh("missing.obj");
      Assert::AreEqual(ASizeT{2}, missing->getFaceCount(), L"the mesh loads all the same", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, missing->getMaterials().size(), L"with its material", LINE_INFO());
      Assert::IsNull(missing->getCutout(1), L"no cutout of an image that isn't there", LINE_INFO());
      Assert::IsNull(missing->getNormalMap(1), L"nor a normal map", LINE_INFO());

      const auto* const other = resources.getMesh("other.obj");
      Assert::AreEqual(ASizeT{2}, other->getFaceCount(), L"loads", LINE_INFO());
      Assert::IsNull(other->getCutout(1), L"no cutout of a format it doesn't take", LINE_INFO());
      Assert::IsNull(other->getNormalMap(1), L"nor a normal map", LINE_INFO());

      const auto* const plain = resources.getMesh("plain.obj");
      Assert::IsNull(plain->getCutout(1), L"none without map_d", LINE_INFO());
      Assert::IsNull(plain->getNormalMap(1), L"none without a normal map", LINE_INFO());
    }

    TEST_METHOD(objMeshesTakeTheNormalMapsOfTheirMaterials) {
      const TextureDirectory directory;
      // red 255 and 0: along u and against it
      writePNG("normals.png", {255, 0, 255}, {0, 255, 255});
      writeFlatJpeg("textures/flat.jpg");
      writeLeafMesh("bumpy", "map_Bump -bm 0.5 maps/normals.png\n");
      writeLeafMesh("whole", "norm normals.png\n");
      writeLeafMesh("flat", "norm -bm 0 normals.png\n");
      writeLeafMesh("jpeg", "bump flat.jpg\n");
      Resources resources;
      const auto tolerance = static_cast<Float>(1e-5);

      const auto* const bumpy = resources.getMesh("bumpy.obj");
      const auto* const half = bumpy->getNormalMap(1);
      Assert::IsNotNull(half, L"the image of data/textures", LINE_INFO());
      Assert::IsNull(bumpy->getCutout(1), L"no cutout", LINE_INFO());
      const auto left = half->sample(uv(0.25));
      Assert::AreEqual(Half<Float>(), x(left), tolerance, L"red 255 times -bm", LINE_INFO());
      Assert::AreEqual(-Half<Float>(), y(left), tolerance, L"green 0 times -bm", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(left), tolerance, L"blue 255", LINE_INFO());
      Assert::AreEqual(-Half<Float>(), x(half->sample(uv(0.75))), tolerance, L"the second texel", LINE_INFO());

      const auto* const whole = resources.getMesh("whole.obj")->getNormalMap(1);
      Assert::IsNotNull(whole, L"norm", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(whole->sample(uv(0.25))), tolerance, L"as the image tells", LINE_INFO());
      Assert::IsTrue(whole != half, L"a map of its own", LINE_INFO());

      Assert::IsNull(resources.getMesh("flat.obj")->getNormalMap(1), L"a strength of 0 bends nothing", LINE_INFO());

      const auto* const jpeg = resources.getMesh("jpeg.obj")->getNormalMap(1);
      Assert::IsNotNull(jpeg, L"a .jpg", LINE_INFO());
      // the flat image's red 200 and blue 50
      const auto flat = jpeg->sample(uv(0.5));
      Assert::AreEqual(static_cast<Float>(2 * 200.0 / 255.0 - 1), x(flat), static_cast<Float>(0.04), L"its red",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(2 * 50.0 / 255.0 - 1), z(flat), static_cast<Float>(0.04), L"its blue",
                       LINE_INFO());

      // the hits' normals are bent: towards +x in the left half, towards -x in the right one
      const auto* const mesh = resources.getMesh("whole.obj");
      for (const auto side : {-1, 1}) {
        FacetIntersection hit{};
        const RayCast rayCast{
            Ray{Float4{static_cast<Float>(0.25 * side), static_cast<Float>(0.1), static_cast<Float>(5), One<Float>()},
                -OneZ<Float4>()},
            Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
        };
        Assert::AreEqual(static_cast<Float>(5), mesh->findNearestIntersection(rayCast, nullptr, hit),
                         static_cast<Float>(1e-4), L"hits the square", LINE_INFO());
        Assert::IsTrue(x(hit.smoothedNormal) * static_cast<Float>(side) < static_cast<Float>(-0.5),
                       L"bent along u or against it", LINE_INFO());
        Assert::AreEqual(One<Float>(), z(hit.surfaceNormal), static_cast<Float>(1e-5), L"the facet's own stays",
                         LINE_INFO());
      }
    }

    TEST_METHOD(objMeshesTakeBothMapsAndKeepThemPerMaterial) {
      const TextureDirectory directory;
      writePNG("mask.png", Black, White);
      writePNG("normals.png", {128, 128, 255}, {128, 128, 255});
      std::filesystem::create_directories("meshes");
      {
        std::ofstream obj("meshes/pair.obj");
        obj << "mtllib pair.mtl\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
               "usemtl bark\nf 1/1 2/2 3/3\nusemtl leaf\nf 1/1 3/3 4/4\n";
        std::ofstream mtl("meshes/pair.mtl");
        mtl << "newmtl leaf\nmap_d mask.png\nnorm normals.png\nnewmtl bark\nKd 1 0 0\n";
      }
      Resources resources;
      const auto* const mesh = resources.getMesh("pair.obj");
      Assert::AreEqual(ASizeT{2}, mesh->getMaterials().size(), L"two materials", LINE_INFO());
      Assert::AreEqual(std::string("bark"), mesh->getMaterials()[0].name, L"in the facets' order", LINE_INFO());
      Assert::IsNull(mesh->getCutout(1), L"the bark has no cutout", LINE_INFO());
      Assert::IsNull(mesh->getNormalMap(1), L"nor a normal map", LINE_INFO());
      Assert::IsNotNull(mesh->getCutout(2), L"the leaf's cutout, by the hits' number of its material", LINE_INFO());
      Assert::IsNotNull(mesh->getNormalMap(2), L"and its normal map", LINE_INFO());
      Assert::IsTrue(mesh == resources.getMesh("pair.obj"), L"loaded once, with its maps", LINE_INFO());
    }

    // A binary glTF file with its images inside: the mesh with its material, cut out by the base colour's alpha at
    // the material's cutoff and with its normal map; its images as textures by their names
    TEST_METHOD(gltfMeshesBringTheirImages)
    {
        const TextureDirectory directory;
        std::filesystem::create_directories("meshes");
        GltfData data;
        data.floats("VEC3", {-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0});
        data.floats("VEC3", {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1});
        data.floats("VEC2", {0, 1, 1, 1, 1, 0, 0, 0});
        // tangents along y: the file's, not those the texture coordinates tell
        data.floats("VEC4", {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1});
        data.indices({0, 1, 2, 0, 2, 3});
        // an opacity of 100 on the left and of 60 on the right, and a tilt along the tangent
        const auto colour = data.view(rgbaPNG(2, 1, {255, 0, 0, 100, 0, 128, 0, 60}));
        const auto normals = data.view(rgbaPNG(1, 1, {255, 128, 255, 255}));
        const auto image = [](const int view)
        {
            return "{\"mimeType\": \"image/png\", \"bufferView\": " + std::to_string(view) + "}";
        };
        const auto members =
            "\"scenes\": [{\"nodes\": [0]}], \"nodes\": [{\"mesh\": 0}], \"meshes\": [{\"primitives\": "
            "[{\"attributes\": {\"POSITION\": 0, \"NORMAL\": 1, \"TEXCOORD_0\": 2, \"TANGENT\": 3}, \"indices\": 4, "
            "\"material\": 0}]}], "
            "\"materials\": [{\"name\": \"leaf\", \"alphaMode\": \"MASK\", \"alphaCutoff\": 0.3, "
            "\"pbrMetallicRoughness\": "
            "{\"baseColorTexture\": {\"index\": 0}}, \"normalTexture\": {\"index\": 1}}], "
            "\"textures\": [{\"source\": 0}, {\"source\": 1}], \"images\": ["
            + image(colour) + ", " + image(normals) + "]";
        writeBinary("meshes/leaf.glb", data.binary(members));
        writeBinary("meshes/broken.gltf", "{}");

        Resources resources;
        const auto* const mesh = resources.getMesh("leaf.glb");
        Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"the square", LINE_INFO());
        Assert::IsTrue(mesh == resources.getMesh("leaf.glb"), L"loaded once", LINE_INFO());
        Assert::AreEqual(std::string("leaf"), mesh->getMaterials()[0].name, L"its material", LINE_INFO());
        Assert::AreEqual(std::string("leaf.glb#0"), mesh->getMaterials()[0].diffuseTexture, L"its image", LINE_INFO());
        const auto* const mask = mesh->getCutout(1);
        Assert::IsNotNull(mask, L"cut out by its alpha", LINE_INFO());
        Assert::IsTrue(mask->covers(uv(0.25)), L"100 of 255 is above the cutoff", LINE_INFO());
        Assert::IsFalse(mask->covers(uv(0.75)), L"60 is below it", LINE_INFO());

        const auto down = [](const double px)
        {
            return RayCast{
                Ray{Float4{static_cast<Float>(px), static_cast<Float>(0.1), static_cast<Float>(5), One<Float>()},
                    -OneZ<Float4>()},
                Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
            };
        };
        FacetIntersection hit{};
        Assert::AreEqual(
            static_cast<Float>(5), mesh->findNearestIntersection(down(-0.25), nullptr, hit), static_cast<Float>(1e-4),
            L"there on the left", LINE_INFO()
        );
        Assert::AreEqual(One<UInt_32>(), hit.material, L"in its material", LINE_INFO());
        Assert::AreEqual(
            static_cast<Float>(0.6), y(hit.texCoords), static_cast<Float>(1e-4), L"the image's row upwards", LINE_INFO()
        );
        Assert::IsTrue(y(hit.smoothedNormal) > static_cast<Float>(0.7), L"bent along the file's tangent", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), x(hit.smoothedNormal), static_cast<Float>(0.01), L"not along u", LINE_INFO());
        FacetIntersection miss{};
        Assert::AreEqual(
            static_cast<Float>(100), mesh->findNearestIntersection(down(0.25), nullptr, miss), L"open on the right",
            LINE_INFO()
        );

        const auto* const decoded = resources.getTexture("leaf.glb#0");
        const auto* const linear = resources.getLinearTexture("leaf.glb#0");
        Assert::IsNotNull(decoded, L"as a texture", LINE_INFO());
        Assert::IsNotNull(linear, L"and as it is", LINE_INFO());
        Assert::AreEqual(One<Float>(), x((*decoded)[0]), static_cast<Float>(1e-5), L"red", LINE_INFO());
        Assert::AreEqual(
            static_cast<Float>(128.0 / 255), y((*linear)[1]), static_cast<Float>(1e-5), L"as it is", LINE_INFO()
        );
        Assert::AreEqual(
            static_cast<Float>(0.2158605), y((*decoded)[1]), static_cast<Float>(1e-4), L"decoded from sRGB", LINE_INFO()
        );
        Assert::IsTrue(decoded == resources.getTexture("leaf.glb#0"), L"loaded once", LINE_INFO());
        Assert::IsNull(resources.getTexture("leaf.glb#2"), L"no such image", LINE_INFO());
        Assert::IsNull(resources.getTexture("missing.glb#0"), L"no such file", LINE_INFO());
        for (const auto* const name : {"broken.gltf", "missing.glb"})
        {
            Assert::AreEqual(ASizeT{0}, resources.getMesh(name)->getFaceCount(), L"no faces", LINE_INFO());
        }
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
        return Resources::Counts{builtIn.meshes + files, files, 0, 0, 0};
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

    TEST_METHOD(landscapesAreGeneratedOnceByTheirParameters) {
      Resources resources;
      LandscapeParameters parameters;
      parameters.resolution = 24;
      const auto first = resources.getLandscape(parameters);
      Assert::IsTrue(first.mesh->isClosed(), L"a block", LINE_INFO());
      Assert::IsTrue(first.seconds > 0.0, L"its time", LINE_INFO());
      Assert::IsTrue(first.mesh == resources.getLandscape(parameters).mesh, L"the same", LINE_INFO());

      // another clearing changes the ground it had
      auto levelled = parameters;
      levelled.clearings = {{.outline = {NegativeOne<Float2>(), Float2(One<Float>(), NegativeOne<Float>()),
                                         One<Float2>()},
                             .height = static_cast<Float>(9)}};
      const auto second = resources.getLandscape(levelled);
      Assert::IsFalse(first.mesh == second.mesh, L"another", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(9), y(second.mesh->getBounding().maximum), static_cast<Float>(1e-5),
                       L"levelled", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, resources.counts().landscapes, L"both", LINE_INFO());
    }

    TEST_METHOD(treesGrowOnceByTheirParameters) {
      Resources resources;
      TreeParameters parameters;
      parameters.levels.emplace_back();
      const auto first = resources.getTree(parameters);
      Assert::IsTrue(first.mesh->getFaceCount() > Zero<ASizeT>(), L"grown", LINE_INFO());
      Assert::IsTrue(first.leaves > Zero<ASizeT>() && first.branches > One<ASizeT>(), L"its parts", LINE_INFO());
      Assert::IsTrue(first.mesh == resources.getTree(parameters).mesh, L"the same", LINE_INFO());
      parameters.levels[0].count = 5;
      const auto second = resources.getTree(parameters);
      Assert::IsTrue(first.mesh != second.mesh, L"another", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, resources.counts().trees, L"both", LINE_INFO());
      ++parameters.seed;
      Assert::IsNotNull(resources.getTree(parameters).mesh.get(), L"dropped", LINE_INFO());
      resources.releaseGenerated();
      Assert::AreEqual(ASizeT{2}, resources.counts().trees, L"those that are held", LINE_INFO());
    }

    TEST_METHOD(growsManyTreesAtTheSameTime) {
      // as many as take a thread each, two of them the same and one held before: those that one after the other gives
      constexpr auto Count = 40;
      std::vector<TreeParameters> wanted;
      for (auto index = 0; index < Count; ++index) {
        auto &parameters = wanted.emplace_back();
        parameters.levels.emplace_back();
        parameters.seed = static_cast<UInt_32>(index);
      }
      wanted.push_back(wanted[3]);
      Resources together;
      const auto held = together.getTree(wanted[5]);
      together.growTrees(wanted);
      Assert::AreEqual(static_cast<ASizeT>(Count), together.counts().trees, L"each once", LINE_INFO());
      Resources alone;
      for (const auto &parameters : wanted) {
        const auto expected = alone.getTree(parameters);
        const auto found = together.getTree(parameters);
        Assert::AreEqual(expected.leaves, found.leaves, L"leaves", LINE_INFO());
        Assert::AreEqual(expected.branches, found.branches, L"branches", LINE_INFO());
        const auto &vertices = expected.mesh->getVertices();
        const auto &foundVertices = found.mesh->getVertices();
        Assert::AreEqual(vertices.size(), foundVertices.size(), L"vertices", LINE_INFO());
        for (auto vertex = Zero<ASizeT>(); vertex < vertices.size(); ++vertex) {
          Assert::IsTrue(allTrue(vertices[vertex] == foundVertices[vertex]), L"in the same places", LINE_INFO());
        }
      }
      Assert::AreEqual(static_cast<ASizeT>(Count), together.counts().trees, L"none grew again", LINE_INFO());
      Assert::IsTrue(held.mesh == together.getTree(wanted[5]).mesh, L"the one from before", LINE_INFO());
    }

    TEST_METHOD(releasesTheLandscapesThatNobodyHolds) {
      Resources resources;
      LandscapeParameters parameters;
      parameters.resolution = 8;
      auto held = resources.getLandscape(parameters);
      parameters.seed = 2;
      Assert::IsNotNull(resources.getLandscape(parameters).mesh.get(), L"dropped", LINE_INFO());
      resources.releaseGenerated();
      Assert::AreEqual(ASizeT{1}, resources.counts().landscapes, L"an edit's one goes", LINE_INFO());

      // a scene's landscapes stay for the way back to it, as its files do
      const auto openAnother = [&] {
        resources.beginScene();
        resources.startBuild();
        resources.finishBuild();
        resources.releaseGenerated();
        return resources.counts().landscapes;
      };
      const auto* const mesh = held.mesh.get();
      held.mesh = nullptr;
      Assert::AreEqual(ASizeT{1}, openAnother(), L"one scene on", LINE_INFO());
      parameters.seed = 1;
      Assert::IsTrue(mesh == resources.getLandscape(parameters).mesh.get(), L"not generated again", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, openAnother(), L"one scene on", LINE_INFO());
      Assert::AreEqual(ASizeT{0}, openAnother(), L"two scenes on", LINE_INFO());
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
