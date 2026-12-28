#include "scenemodel_tests.h"

#include <scenemodel/mesh_materials.h>

#include <algorithm>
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

            material.metallic = Zero<Float>();
            model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Plastic, L"Pm 0: plastic", LINE_INFO());
            Assert::IsFalse(model.partlyMetal(), L"no metal in it", LINE_INFO());
        }

        TEST_METHOD(aPartlyMetallicMaterialIsPlasticOfThatMetalness)
        {
            // no Ks, Ns or Pr: the metal reflects all the same
            raytracer::MeshMaterial material;
            material.metallic = static_cast<Float>(0.75);
            material.diffuseTexture = "worn.png";
            const auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Plastic, L"plastic", LINE_INFO());
            assertNear(0.75, model.metalness, L"of the metalness Pm");
            assertNear(0.04, model.specular, L"the coat's F0");
            Assert::IsTrue(model.channelOverride(MaterialChannel::Diffusion).has_value(), L"map_Kd", LINE_INFO());
            Assert::IsFalse(model.channelOverride(MaterialChannel::Metalness).has_value(), L"no image", LINE_INFO());
        }

        TEST_METHOD(aMetalnessImageIsTheMetalnessChannel)
        {
            auto material = blenderDefault();
            // Pm doesn't count where there is an image
            material.metallic = One<Float>();
            material.metallicTexture = "textures/orm.png";
            material.metallicChannel = raytracer::ImageChannel::Blue;
            const auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Plastic, L"plastic", LINE_INFO());
            Assert::IsTrue(model.partlyMetal(), L"partly metal", LINE_INFO());
            assertNear(0, model.metalness, L"the image alone");
            const auto& metalness = model.channelOverride(MaterialChannel::Metalness);
            Assert::IsTrue(metalness.has_value(), L"map_Pm is the metalness", LINE_INFO());
            Assert::AreEqual(std::string("orm.png"), metalness->texture, L"without its folders", LINE_INFO());
            Assert::IsTrue(metalness->linear, L"as it is", LINE_INFO());
            Assert::IsTrue(metalness->imageChannel == raytracer::ImageChannel::Blue, L"its channel", LINE_INFO());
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

        TEST_METHOD(aGltfMaterialsFactorsMultiplyItsImages)
        {
            raytracer::MeshMaterial material;
            material.gltf = true;
            material.diffuse = Float3{Half<Float>(), One<Float>(), static_cast<Float>(0.25)};
            material.roughness = Half<Float>();
            material.metallic = Zero<Float>();
            auto model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Plastic, L"a coat on every surface", LINE_INFO());
            assertLinear(model.color, 0.5, 1, 0.25, L"the base colour");
            assertNear(0.25, model.roughness, L"the GGX alpha is the roughness squared");
            assertNear(0.04, model.specular, L"the F0 of the index 1.5");
            assertNear(0, model.metalness, L"no metal");
            Assert::IsTrue(
                std::ranges::none_of(model.channels, [](const auto& channel) { return channel.has_value(); }),
                L"no images", LINE_INFO()
            );

            material.metallic = Half<Float>();
            assertNear(0.5, materialOfMesh(material).metalness, L"half a metal");
            material.metallic = One<Float>();
            Assert::IsTrue(materialOfMesh(material).type == MaterialType::Metal, L"a metal alone", LINE_INFO());

            // the packed image and the base colour's, times the factors where they aren't 1
            material.diffuseTexture = "chair.glb#0";
            material.roughnessTexture = material.metallicTexture = "chair.glb#1";
            material.roughnessChannel = raytracer::ImageChannel::Green;
            material.metallicChannel = raytracer::ImageChannel::Blue;
            model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Plastic, L"by its image", LINE_INFO());
            const auto metalness = *model.channelOverride(MaterialChannel::Metalness);
            Assert::IsTrue(metalness.kind == ChannelKind::Texture && metalness.linear, L"the image alone", LINE_INFO());
            Assert::IsTrue(metalness.imageChannel == raytracer::ImageChannel::Blue, L"its blue", LINE_INFO());
            Assert::AreEqual(std::string("chair.glb#1"), metalness.texture, L"by its name", LINE_INFO());
            const auto roughness = *model.channelOverride(MaterialChannel::Roughness);
            Assert::IsTrue(roughness.kind == ChannelKind::Product, L"a product", LINE_INFO());
            Assert::AreEqual(ASizeT{3}, roughness.factors.size(), L"the image squared, the factor", LINE_INFO());
            Assert::IsTrue(roughness.factors[0] == roughness.factors[1], L"squared", LINE_INFO());
            Assert::IsTrue(roughness.factors[0].imageChannel == raytracer::ImageChannel::Green, L"green", LINE_INFO());
            assertLinear(roughness.factors[2].color, 0.25, 0.25, 0.25, L"the factor squared");
            const auto diffusion = *model.channelOverride(MaterialChannel::Diffusion);
            Assert::AreEqual(ASizeT{2}, diffusion.factors.size(), L"the image and the colour", LINE_INFO());
            Assert::IsFalse(diffusion.factors[0].linear, L"decoded from sRGB", LINE_INFO());
            assertLinear(diffusion.factors[1].color, 0.5, 1, 0.25, L"the colour");

            // what it emits comes on top, brighter than 1 too
            material.metallicTexture.clear();
            material.emission = Float3{static_cast<Float>(4), Two<Float>(), One<Float>()};
            model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Metal, L"still a metal", LINE_INFO());
            Assert::IsTrue(
                model.channelOverride(MaterialChannel::Specular).has_value()
                    && !model.channelOverride(MaterialChannel::Diffusion).has_value(),
                L"whose colour is the specular channel's", LINE_INFO()
            );
            assertLinear(model.channelOverride(MaterialChannel::Emittance)->color, 4, 2, 1, L"what it emits");
            material.emissionTexture = "chair.glb#2";
            Assert::AreEqual(
                ASizeT{2}, materialOfMesh(material).channelOverride(MaterialChannel::Emittance)->factors.size(),
                L"times its image", LINE_INFO()
            );

            material.opacity = Zero<Float>();
            material.ior = static_cast<Float>(1.33);
            model = materialOfMesh(material);
            Assert::IsTrue(model.type == MaterialType::Dielectric, L"clear glass", LINE_INFO());
            assertNear(1.33, model.ior, L"of its index");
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
