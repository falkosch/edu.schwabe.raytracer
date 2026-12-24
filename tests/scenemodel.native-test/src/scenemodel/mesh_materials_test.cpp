#include "scenemodel_tests.h"

#include <scenemodel/mesh_materials.h>

#include <cmath>
#include <filesystem>
#include <fstream>

namespace scenemodel::test
{
    namespace
    {
        void assertLinear(const Color& color, const double r, const double g, const double b, const wchar_t* const what)
        {
            Assert::IsTrue(color.space == ColorSpace::LinearSRGB, L"linear sRGB", LINE_INFO());
            Assert::IsTrue(
                allTrue(color.values == Float3{static_cast<Float>(r), static_cast<Float>(g), static_cast<Float>(b)}),
                what, LINE_INFO()
            );
        }

        void assertNear(const double expected, const Float actual, const wchar_t* const what)
        {
            Assert::AreEqual(static_cast<Float>(expected), actual, static_cast<Float>(1e-5), what, LINE_INFO());
        }

        // What Blender writes for its default material
        raytracer::MeshMaterial blenderDefault()
        {
            raytracer::MeshMaterial material;
            material.name = "Material";
            material.specular = Half<Float3>();
            material.shininess = static_cast<Float>(250);
            material.ior = static_cast<Float>(1.5);
            return material;
        }
    }

    TEST_CLASS(MeshMaterialsTest)
    {
    public:
        TEST_METHOD(aDiffuseAndSpecularMaterialIsPlastic)
        {
            auto material = blenderDefault();
            material.diffuse = Float3{Half<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.125)};
            const auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Plastic, L"plastic", LINE_INFO());
            assertLinear(model.color, 0.5, 0.25, 0.125, L"Kd as its colour");
            assertNear(0.5, model.roughness, L"Ns 250: 1 - sqrt(0.25)");
            assertNear(0.04, model.specular, L"the F0 of Ni 1.5");
            Assert::IsFalse(model.channelOverride(MaterialChannel::Diffusion).has_value(), L"no image", LINE_INFO());
        }

        TEST_METHOD(theRoughnessIsPrBeforeNsAndHalfWithoutEither)
        {
            auto material = blenderDefault();
            material.roughness = static_cast<Float>(0.3);
            assertNear(0.3, materialOfMesh(material).roughness, L"Pr before Ns");
            material.roughness = static_cast<Float>(1.5);
            assertNear(1, materialOfMesh(material).roughness, L"at most 1");
            material.roughness.reset();
            material.shininess = static_cast<Float>(1000);
            assertNear(0, materialOfMesh(material).roughness, L"Ns 1000: a mirror");
            material.shininess = static_cast<Float>(4000);
            assertNear(0, materialOfMesh(material).roughness, L"Ns beyond 1000");
            material.shininess = Zero<Float>();
            assertNear(1, materialOfMesh(material).roughness, L"Ns 0: rough");
            material.shininess.reset();
            assertNear(0.5, materialOfMesh(material).roughness, L"neither: 0.5");
        }

        TEST_METHOD(anIndexOfOneOrLessCountsAsGlasss)
        {
            auto material = blenderDefault();
            material.ior = One<Float>();
            assertNear(0.04, materialOfMesh(material).specular, L"Ni 1: 1.5");
            material.ior.reset();
            assertNear(0.04, materialOfMesh(material).specular, L"no Ni: 1.5");
            material.ior = Two<Float>();
            assertNear(1.0 / 9.0, materialOfMesh(material).specular, L"Ni 2");
        }

        TEST_METHOD(aMaterialWithoutSpecularStatementsIsMatte)
        {
            raytracer::MeshMaterial material;
            material.diffuse = Float3{One<Float>(), Zero<Float>(), Zero<Float>()};
            const auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Matte, L"matte", LINE_INFO());
            assertLinear(model.color, 1, 0, 0, L"Kd as its colour");
        }

        TEST_METHOD(imagesBecomeChannelsByTheirFileNames)
        {
            auto material = blenderDefault();
            material.diffuseTexture = "textures\\wood/oak diffuse.png";
            material.roughnessTexture = "../maps/oak_rough.jpg";
            const auto model = materialOfMesh(material);
            const auto& diffusion = model.channelOverride(MaterialChannel::Diffusion);
            Assert::IsTrue(diffusion.has_value(), L"map_Kd is the diffusion", LINE_INFO());
            Assert::IsTrue(diffusion->kind == ChannelKind::Texture, L"an image", LINE_INFO());
            Assert::AreEqual(std::string("oak diffuse.png"), diffusion->texture, L"without its folders", LINE_INFO());
            Assert::IsFalse(diffusion->linear, L"decoded from sRGB", LINE_INFO());
            const auto& roughness = model.channelOverride(MaterialChannel::Roughness);
            Assert::IsTrue(roughness.has_value(), L"map_Pr is the roughness", LINE_INFO());
            Assert::AreEqual(std::string("oak_rough.jpg"), roughness->texture, L"without its folders", LINE_INFO());
            Assert::IsTrue(roughness->linear, L"as it is", LINE_INFO());
            Assert::AreEqual(std::string("plain.ppm"), meshTextureName("plain.ppm"), L"a name alone", LINE_INFO());
        }

        TEST_METHOD(theRoughnessImageTakesTheChannelTheFileNames)
        {
            auto material = blenderDefault();
            material.roughnessTexture = "textures/orm.png";
            material.diffuseTexture = "colour.png";
            const auto channelOf = [&](const raytracer::ImageChannel written)
            {
                material.roughnessChannel = written;
                const auto model = materialOfMesh(material);
                const auto& roughness = model.channelOverride(MaterialChannel::Roughness);
                Assert::IsTrue(roughness.has_value(), L"map_Pr is the roughness", LINE_INFO());
                Assert::IsTrue(roughness->kind == ChannelKind::Texture, L"an image", LINE_INFO());
                Assert::AreEqual(std::string("orm.png"), roughness->texture, L"without its folders", LINE_INFO());
                Assert::IsTrue(roughness->linear, L"as it is", LINE_INFO());
                Assert::IsTrue(
                    model.channelOverride(MaterialChannel::Diffusion)->imageChannel == raytracer::ImageChannel::All,
                    L"the diffuse image keeps its colour", LINE_INFO()
                );
                return roughness->imageChannel;
            };
            Assert::IsTrue(channelOf(raytracer::ImageChannel::Red) == raytracer::ImageChannel::Red, L"r", LINE_INFO());
            Assert::IsTrue(
                channelOf(raytracer::ImageChannel::Green) == raytracer::ImageChannel::Green, L"g", LINE_INFO()
            );
            Assert::IsTrue(channelOf(raytracer::ImageChannel::Blue) == raytracer::ImageChannel::Blue, L"b", LINE_INFO());
            Assert::IsTrue(
                channelOf(raytracer::ImageChannel::All) == raytracer::ImageChannel::All, L"none named: its colour",
                LINE_INFO()
            );
            // what an image of the scene doesn't keep, or what its grey is anyway
            Assert::IsTrue(
                channelOf(raytracer::ImageChannel::Alpha) == raytracer::ImageChannel::All, L"m: its colour",
                LINE_INFO()
            );
            Assert::IsTrue(
                channelOf(raytracer::ImageChannel::Luminance) == raytracer::ImageChannel::All, L"l: its colour",
                LINE_INFO()
            );
        }

        TEST_METHOD(cutoutsAndNormalMapsAreNoMaterials)
        {
            auto material = blenderDefault();
            const auto plain = materialOfMesh(material);
            material.opacityTexture = "leaf_mask.png";
            material.opacityChannel = raytracer::ImageChannel::Alpha;
            material.normalTexture = "leaf_normal.png";
            material.normalStrength = Half<Float>();
            Assert::IsTrue(materialOfMesh(material) == plain, L"the mesh's own, not the material's", LINE_INFO());
        }

        TEST_METHOD(aMetallicMaterialIsMetal)
        {
            auto material = blenderDefault();
            material.diffuse = Float3{One<Float>(), static_cast<Float>(0.75), static_cast<Float>(0.25)};
            material.metallic = One<Float>();
            auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Metal, L"metal", LINE_INFO());
            assertLinear(model.color, 1, 0.75, 0.25, L"Kd as its colour");

            material.diffuseTexture = "brass.png";
            model = materialOfMesh(material);
            Assert::IsTrue(
                model.channelOverride(MaterialChannel::Specular).has_value(), L"map_Kd is its F0", LINE_INFO()
            );
            Assert::IsFalse(model.channelOverride(MaterialChannel::Diffusion).has_value(), L"no diffusion", LINE_INFO());

            material.metallic = static_cast<Float>(0.25);
            Assert::IsTrue(materialOfMesh(material).type == MaterialType::Plastic, L"below 0.5: plastic", LINE_INFO());
        }

        TEST_METHOD(aMaterialThatLetsLightThroughIsGlass)
        {
            auto material = blenderDefault();
            material.opacity = static_cast<Float>(0.25);
            material.ior = static_cast<Float>(1.33);
            const auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Dielectric, L"d below 1: a dielectric", LINE_INFO());
            assertNear(1.33, model.ior, L"of the index Ni");
            Assert::IsFalse(model.absorbs(), L"clear", LINE_INFO());

            material.opacity = One<Float>();
            for (const auto illumination : {4, 6, 7, 9})
            {
                material.illumination = illumination;
                Assert::IsTrue(
                    materialOfMesh(material).type == MaterialType::Dielectric, L"a glass illum", LINE_INFO()
                );
            }
            material.illumination = 3;
            Assert::IsTrue(materialOfMesh(material).type == MaterialType::Plastic, L"illum 3 is opaque", LINE_INFO());
        }

        TEST_METHOD(aMaterialThatEmitsIsEmissive)
        {
            auto material = blenderDefault();
            material.emission = Float3{static_cast<Float>(4), Two<Float>(), One<Float>()};
            auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Emissive, L"emissive", LINE_INFO());
            assertLinear(model.color, 1, 0.5, 0.25, L"Ke at its largest channel as 1");
            assertNear(4, model.brightness, L"that channel as the brightness");

            material.emission = Zero<Float3>();
            material.emissionTexture = "screen.png";
            model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Emissive, L"an image alone emits too", LINE_INFO());
            assertNear(1, model.brightness, L"as the image is");
            const auto& emittance = model.channelOverride(MaterialChannel::Emittance);
            Assert::IsTrue(emittance.has_value(), L"map_Ke is the emittance", LINE_INFO());
            Assert::AreEqual(std::string("screen.png"), emittance->texture, L"its name", LINE_INFO());
        }

        TEST_METHOD(aMeshsMaterialsAreItsFilesButTheReplacedOnes)
        {
            const auto directory = std::filesystem::temp_directory_path() / "scenemodel_mesh_materials_test";
            std::filesystem::create_directories(directory);
            const auto file = directory / "pair.obj";
            {
                std::ofstream obj{file};
                obj << "mtllib pair.mtl\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n"
                       "usemtl first\nf 1 2 3\nusemtl second\nf 1 3 4\n";
                std::ofstream mtl{directory / "pair.mtl"};
                mtl << "newmtl first\nKd 1 0 0\nKs 0.5 0.5 0.5\nnewmtl second\nKd 0 1 0\n";
            }
            const auto mesh = raytracer::Mesh::loadFromObjFile(file.string(), nullptr, nullptr);
            std::error_code error;
            std::filesystem::remove_all(directory, error);

            const auto ofFile = meshMaterials(*mesh);
            Assert::AreEqual(Two<ASizeT>(), ofFile.size(), L"the file's two", LINE_INFO());
            Assert::AreEqual(std::string("first"), ofFile[0].name, L"by their names", LINE_INFO());
            Assert::IsTrue(ofFile[0].material.type == MaterialType::Plastic, L"the first: plastic", LINE_INFO());
            Assert::AreEqual(std::string("second"), ofFile[1].name, L"in the file's order", LINE_INFO());
            Assert::IsTrue(ofFile[1].material.type == MaterialType::Matte, L"the second: matte", LINE_INFO());

            MaterialModel gold;
            gold.type = MaterialType::Metal;
            const auto replaced = meshMaterials(*mesh, {{"second", gold}, {"no such material", gold}});
            Assert::AreEqual(Two<ASizeT>(), replaced.size(), L"still the file's two", LINE_INFO());
            Assert::IsTrue(replaced[0] == ofFile[0], L"the first as the file describes it", LINE_INFO());
            Assert::IsTrue(replaced[1].material == gold, L"the second replaced", LINE_INFO());
            Assert::AreEqual(std::string("second"), replaced[1].name, L"under its name", LINE_INFO());
        }
    };
}
