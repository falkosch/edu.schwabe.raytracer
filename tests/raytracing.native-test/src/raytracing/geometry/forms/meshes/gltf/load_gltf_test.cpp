#include "raytracing_tests.h"

#include "GltfData.h"
#include "../../../../common/TempFile.h"

#include <raytracing/geometry/forms/meshes/gltf/load_gltf.h>
#include <raytracing/geometry/forms/meshes/gltf/load_gltf_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <limits>

namespace raytracer::test
{
    namespace
    {
        void assertVector(const std::array<double, 3>& expected, const Float4& actual, const wchar_t* const what)
        {
            const std::array values{x(actual), y(actual), z(actual)};
            for (std::size_t lane = 0; lane < 3; ++lane)
            {
                Assert::AreEqual(
                    static_cast<Float>(expected[lane]), values[lane], static_cast<Float>(1e-5), what, LINE_INFO()
                );
            }
        }

        [[nodiscard]] GltfModel load(const std::string& content, const char* const extension = ".gltf")
        {
            const TempFile file{extension};
            writeBinary(file.str(), content);
            GltfModel model;
            std::string error;
            const auto loaded = loadGltf(file.str(), "model.glb", model, error);
            Assert::IsTrue(loaded, std::wstring(error.begin(), error.end()).c_str(), LINE_INFO());
            return model;
        }

        void assertFails(const std::string& content, const wchar_t* const what, const std::string& reason = {})
        {
            const TempFile file{".gltf"};
            writeBinary(file.str(), content);
            GltfModel model;
            std::string error;
            Assert::IsFalse(loadGltf(file.str(), "model.glb", model, error), what, LINE_INFO());
            Assert::IsFalse(error.empty(), what, LINE_INFO());
            Assert::IsTrue(error.find(reason) != std::string::npos, std::wstring(error.begin(), error.end()).c_str(),
                           LINE_INFO());
            Assert::IsTrue(model.mesh.facets.empty() && model.materials.empty(), what, LINE_INFO());
        }

        [[nodiscard]] bool warns(const GltfModel& model, const std::string& of)
        {
            return std::ranges::any_of(
                model.warnings, [&of](const std::string& warning) { return warning.find(of) != std::string::npos; }
            );
        }

        // A corner's position
        [[nodiscard]] Float4 cornerOf(const GltfModel& model, const std::size_t facet, const std::size_t corner)
        {
            return model.mesh.positions[model.mesh.facets[facet].positions[corner]];
        }

        [[nodiscard]] Float4 normalOf(const GltfModel& model, const std::size_t facet, const std::size_t corner)
        {
            return model.mesh.normals[model.mesh.facets[facet].normals[corner]];
        }

        // A triangle (0, 0, 0), (1, 0, 0), (0, 2, 0) with normals along z, texture coordinates and tangents along x
        struct Triangle
        {
            GltfData data;
            int positions = data.floats("VEC3", {0, 0, 0, 1, 0, 0, 0, 2, 0});
            int normals = data.floats("VEC3", {0, 0, 1, 0, 0, 1, 0, 0, 1});
            int texCoords = data.floats("VEC2", {0, 0, 1, 0, 0, 0.25f});
            int tangents = data.floats("VEC4", {1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1});
            int indices = data.indices({0, 1, 2});

            [[nodiscard]] static std::string number(const int value)
            {
                return std::to_string(value);
            }

            // The meshes with one primitive of it, with further members
            [[nodiscard]] std::string mesh(const std::string& more = {}, const std::string& attributes = {}) const
            {
                return "\"meshes\": [{\"primitives\": [{\"attributes\": {\"POSITION\": " + number(positions)
                    + ", \"NORMAL\": " + number(normals) + ", \"TEXCOORD_0\": " + number(texCoords) + ", \"TANGENT\": "
                    + number(tangents) + attributes + "}, \"indices\": " + number(indices) + more + "}]}]";
            }

            [[nodiscard]] static std::string scene(const std::string& node = "{\"mesh\": 0}")
            {
                return ", \"scene\": 0, \"scenes\": [{\"nodes\": [0]}], \"nodes\": [" + node + "]";
            }
        };

        // The material of the members of one, on the triangle
        [[nodiscard]] GltfModel withMaterial(const std::string& material, const std::string& more = {})
        {
            const Triangle triangle;
            return load(triangle.data.embedded(
                triangle.mesh(", \"material\": 0") + Triangle::scene() + ", \"materials\": [" + material
                + "], \"textures\": [{\"source\": 2}, {\"source\": 0}, {\"source\": 1}, {\"extensions\": {}}], "
                  "\"images\": [{\"uri\": \"a.png\"}, {\"uri\": \"b.png\"}, {\"uri\": \"c.png\"}]"
                + more
            ));
        }
    }

    TEST_CLASS(LoadGltfTest)
    {
    public:
        TEST_METHOD(readsItsTrianglesFromEveryContainer)
        {
            const Triangle triangle;
            const auto members = triangle.mesh() + Triangle::scene();
            const TempFile buffer{" buffer.bin"};
            writeBinary(buffer.str(), std::string(triangle.data.bytes.begin(), triangle.data.bytes.end()));
            auto uri = buffer.path.filename().string();
            uri.replace(uri.find(' '), 1, "%20");
            for (const auto& content :
                 {triangle.data.embedded(members), triangle.data.binary(members), triangle.data.json(members, uri),
                  "\xEF\xBB\xBF" + triangle.data.embedded(members)})
            {
                const auto model = load(content);
                Assert::AreEqual(ASizeT{1}, model.mesh.facets.size(), L"one facet", LINE_INFO());
                assertVector({0, 0, 0}, cornerOf(model, 0, 0), L"its first corner");
                assertVector({1, 0, 0}, cornerOf(model, 0, 1), L"its second");
                assertVector({0, 2, 0}, cornerOf(model, 0, 2), L"its third");
                Assert::AreEqual(One<Float>(), w(cornerOf(model, 0, 2)), L"a point", LINE_INFO());
                assertVector({0, 0, 1}, normalOf(model, 0, 1), L"its normal");
                assertVector({0, 1, 0}, model.mesh.texCoords[model.mesh.facets[0].texCoords[0]], L"v upwards");
                assertVector({0, 0.75, 0}, model.mesh.texCoords[model.mesh.facets[0].texCoords[2]], L"v upwards");
                Assert::AreEqual(Zero<UInt_32>(), model.mesh.facets[0].material, L"without a material", LINE_INFO());
                Assert::IsTrue(model.tangents.empty(), L"which nothing asks for", LINE_INFO());
                Assert::IsTrue(model.warnings.empty(), L"nothing left out", LINE_INFO());
            }
        }

        TEST_METHOD(nodesPlaceTheirMeshes)
        {
            const Triangle triangle;
            // a quarter turn about z, twice the size along x before it, moved; and the same as a matrix
            const auto parent = std::string{"\"translation\": [10, 0, 0], \"children\": [1]"};
            const auto turned =
                std::string{"{\"mesh\": 0, \"rotation\": [0, 0, 0.70710678, 0.70710678], \"scale\": [2, 1, 1]}"};
            const auto matrix =
                std::string{"{\"mesh\": 0, \"matrix\": [0, 2, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]}"};
            for (const auto& node : {turned, matrix})
            {
                const auto model =
                    load(triangle.data.embedded(triangle.mesh() + Triangle::scene("{" + parent + "}, " + node)));
                assertVector({10, 0, 0}, cornerOf(model, 0, 0), L"moved");
                assertVector({10, 2, 0}, cornerOf(model, 0, 1), L"stretched, turned and moved");
                assertVector({8, 0, 0}, cornerOf(model, 0, 2), L"turned and moved");
                assertVector({0, 0, 1}, normalize3(normalOf(model, 0, 0)), L"the normal");
            }

            // a turn by 1 about (1, 2, 3), by Rodrigues' formula
            const auto length = std::sqrt(14.0);
            const std::array axis{1 / length, 2 / length, 3 / length};
            const auto part = std::sin(0.5);
            const auto anywhere = load(triangle.data.embedded(
                triangle.mesh()
                + Triangle::scene(
                    "{\"mesh\": 0, \"rotation\": [" + std::to_string(axis[0] * part) + ", "
                    + std::to_string(axis[1] * part) + ", " + std::to_string(axis[2] * part) + ", "
                    + std::to_string(std::cos(0.5)) + "]}"
                )
            ));
            const auto rest = 1 - std::cos(1.0);
            assertVector(
                {std::cos(1.0) + axis[0] * axis[0] * rest, axis[2] * std::sin(1.0) + axis[0] * axis[1] * rest,
                 -axis[1] * std::sin(1.0) + axis[0] * axis[2] * rest},
                cornerOf(anywhere, 0, 1), L"x turned about any axis"
            );
            assertVector(
                {2 * (-axis[2] * std::sin(1.0) + axis[0] * axis[1] * rest),
                 2 * (std::cos(1.0) + axis[1] * axis[1] * rest),
                 2 * (axis[0] * std::sin(1.0) + axis[1] * axis[2] * rest)},
                cornerOf(anywhere, 0, 2), L"y turned about any axis"
            );

            // a normal of a stretched surface stands on it: (1, 1, 0) of the plane x + y = 0, stretched along x
            GltfData data;
            const auto positions = data.floats("VEC3", {0, 0, 0, 0, 0, 1, 1, -1, 0});
            const auto normals = data.floats("VEC3", {1, 1, 0, 1, 1, 0, 1, 1, 0});
            const auto slanted = load(data.embedded(
                "\"meshes\": [{\"primitives\": [{\"attributes\": {\"POSITION\": " + std::to_string(positions)
                + ", \"NORMAL\": " + std::to_string(normals) + "}}]}]"
                + Triangle::scene("{\"mesh\": 0, \"scale\": [2, 1, 1]}")
            ));
            assertVector(
                {1 / std::sqrt(5.0), 2 / std::sqrt(5.0), 0}, normalize3(normalOf(slanted, 0, 0)), L"stands on it"
            );
        }

        TEST_METHOD(aMirroredNodeKeepsTheOutside)
        {
            const Triangle triangle;
            const auto model = load(triangle.data.embedded(
                triangle.mesh(", \"material\": 0") + Triangle::scene("{\"mesh\": 0, \"scale\": [-1, 1, 1]}")
                + ", \"materials\": [{\"normalTexture\": {\"index\": 0}}], \"textures\": [{\"source\": 0}], "
                  "\"images\": [{\"uri\": \"a.png\"}]"
            ));
            const auto flat = cross3(
                cornerOf(model, 0, 1) - cornerOf(model, 0, 0), cornerOf(model, 0, 2) - cornerOf(model, 0, 0)
            );
            Assert::IsTrue(z(flat) > Zero<Float>(), L"still counterclockwise from +z", LINE_INFO());
            Assert::IsTrue(z(normalOf(model, 0, 0)) > Zero<Float>(), L"where its normals point", LINE_INFO());
            assertVector({-1, 0, 0}, model.tangents[0].v0, L"the tangent mirrored");
            Assert::AreEqual(NegativeOne<Float>(), w(model.tangents[0].v0), L"the bitangent as before", LINE_INFO());
        }

        TEST_METHOD(readsStripsAndFans)
        {
            GltfData data;
            const auto positions = std::to_string(data.floats("VEC3", {0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0, 0, 2, 0}));
            const auto cornersOf = [&](const int mode)
            {
                const auto model = load(data.embedded(
                    "\"meshes\": [{\"primitives\": [{\"mode\": " + std::to_string(mode)
                    + ", \"attributes\": {\"POSITION\": " + positions + "}}]}]" + Triangle::scene()
                ));
                std::vector<std::array<UInt, 3>> corners;
                for (const auto& facet : model.mesh.facets)
                {
                    corners.push_back({facet.positions[0], facet.positions[1], facet.positions[2]});
                    Assert::IsTrue(facet.normals[0] == ObjFacet::None, L"flat", LINE_INFO());
                    Assert::AreEqual(Zero<UInt_32>(), facet.smoothingGroup, L"flat", LINE_INFO());
                }
                return corners;
            };
            using Corners = std::vector<std::array<UInt, 3>>;
            Assert::IsTrue(cornersOf(4) == Corners{{0, 1, 2}}, L"a list, the rest too few", LINE_INFO());
            Assert::IsTrue(cornersOf(5) == Corners{{0, 1, 2}, {1, 3, 2}, {2, 3, 4}}, L"a strip", LINE_INFO());
            Assert::IsTrue(cornersOf(6) == Corners{{1, 2, 0}, {2, 3, 0}, {3, 4, 0}}, L"a fan", LINE_INFO());
        }

        TEST_METHOD(readsEveryKindOfAccessor)
        {
            // positions as normalized shorts between other data, texture coordinates as normalized bytes, the second
            // position replaced
            GltfData data;
            const std::vector<std::int16_t> shorts{0, 0, 0, 7, 32767, 0, 0, 7, 0, -32768, 0, 7};
            const auto view = data.view(bytesOf(shorts), ", \"byteStride\": 8");
            const auto places = data.view({1});
            const auto values = data.view(bytesOf(std::vector<std::int16_t>{0, 0, 32767}));
            data.accessors.push_back(
                "{\"bufferView\": " + std::to_string(view) + ", \"type\": \"VEC3\", \"componentType\": 5122, "
                "\"normalized\": true, \"count\": 3, \"sparse\": {\"count\": 1, \"indices\": {\"bufferView\": "
                + std::to_string(places) + ", \"componentType\": 5121}, \"values\": {\"bufferView\": "
                + std::to_string(values) + "}}}"
            );
            const auto texCoords = data.accessor("VEC2", 5121, 3, {0, 255, 255, 0, 51, 102}, ", \"normalized\": true");
            const auto indices = data.accessor("SCALAR", 5125, 3, bytesOf(std::vector<std::uint32_t>{2, 1, 0}));
            const auto model = load(data.binary(
                "\"extensionsRequired\": [\"KHR_mesh_quantization\"], \"meshes\": [{\"primitives\": [{\"attributes\": "
                "{\"POSITION\": 0, \"TEXCOORD_0\": " + std::to_string(texCoords) + "}, \"indices\": "
                + std::to_string(indices) + "}]}]" + Triangle::scene()
            ));
            assertVector({0, -1, 0}, cornerOf(model, 0, 0), L"no less than -1");
            assertVector({0, 0, 1}, cornerOf(model, 0, 1), L"the one put in its place");
            assertVector({0, 0, 0}, cornerOf(model, 0, 2), L"the first");
            assertVector({0.2, 0.6, 0}, model.mesh.texCoords[2], L"bytes of 255");
        }

        TEST_METHOD(readsAMaterial)
        {
            const auto model = withMaterial(
                "{\"name\": \"paint\", \"pbrMetallicRoughness\": {\"baseColorFactor\": [0.5, 0.25, 1, 1], "
                "\"baseColorTexture\": {\"index\": 0}, \"metallicFactor\": 0.75, \"roughnessFactor\": 0.5, "
                "\"metallicRoughnessTexture\": {\"index\": 1}}, \"normalTexture\": {\"index\": 2, \"scale\": 0.5}, "
                "\"emissiveFactor\": [1, 0.5, 0], \"emissiveTexture\": {\"index\": 0}, \"extensions\": "
                "{\"KHR_materials_emissive_strength\": {\"emissiveStrength\": 4}, "
                "\"KHR_materials_ior\": {\"ior\": 1.8}}}"
            );
            Assert::AreEqual(ASizeT{1}, model.materials.size(), L"one", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), model.mesh.facets[0].material, L"the facet's", LINE_INFO());
            const auto& material = model.materials[0];
            const auto isAbout = [](const double expected, const Float actual, const wchar_t* const what)
            {
                Assert::AreEqual(static_cast<Float>(expected), actual, static_cast<Float>(1e-6), what, LINE_INFO());
            };
            Assert::IsTrue(material.gltf, L"by its own model", LINE_INFO());
            Assert::AreEqual(std::string("paint"), material.name, L"its name", LINE_INFO());
            assertVector({0.5, 0.25, 1}, convert<Float4>(material.diffuse, Zero<Float>()), L"the factor");
            Assert::AreEqual(std::string("model.glb#2"), material.diffuseTexture, L"the texture's image", LINE_INFO());
            isAbout(0.75, *material.metallic, L"the metalness");
            isAbout(0.5, *material.roughness, L"the roughness");
            Assert::AreEqual(std::string("model.glb#0"), material.metallicTexture, L"the packed image", LINE_INFO());
            Assert::AreEqual(std::string("model.glb#0"), material.roughnessTexture, L"the packed image", LINE_INFO());
            Assert::IsTrue(material.metallicChannel == ImageChannel::Blue, L"in blue", LINE_INFO());
            Assert::IsTrue(material.roughnessChannel == ImageChannel::Green, L"in green", LINE_INFO());
            Assert::AreEqual(std::string("model.glb#1"), material.normalTexture, L"the normal map", LINE_INFO());
            isAbout(0.5, material.normalStrength, L"its scale");
            assertVector({4, 2, 0}, convert<Float4>(material.emission, Zero<Float>()), L"the emission's strength");
            Assert::AreEqual(std::string("model.glb#2"), material.emissionTexture, L"its image", LINE_INFO());
            isAbout(1.8, *material.ior, L"the index");
            isAbout(1, material.opacity, L"opaque");
            Assert::IsTrue(material.opacityTexture.empty(), L"not cut out", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, model.tangents.size(), L"the tangents for its normal map", LINE_INFO());
            assertVector({1, 0, 0}, model.tangents[0].v1, L"as the file has them");
            Assert::AreEqual(One<Float>(), w(model.tangents[0].v0), L"their side", LINE_INFO());
            Assert::IsTrue(model.warnings.empty(), L"nothing left out", LINE_INFO());

            const auto defaults = withMaterial("{}").materials[0];
            Assert::AreEqual(std::string("material 0"), defaults.name, L"named by its index", LINE_INFO());
            assertVector({1, 1, 1}, convert<Float4>(defaults.diffuse, Zero<Float>()), L"white");
            isAbout(1, *defaults.metallic, L"a metal");
            isAbout(1, *defaults.roughness, L"rough");
            isAbout(1.5, *defaults.ior, L"the index");
        }

        TEST_METHOD(alphaModesCutOutOrLetLightThrough)
        {
            const auto image = std::string{"\"baseColorTexture\": {\"index\": 1}"};
            const auto cut = withMaterial(
                "{\"alphaMode\": \"MASK\", \"alphaCutoff\": 0.3, \"pbrMetallicRoughness\": {" + image
                + ", \"baseColorFactor\": [1, 1, 1, 0.5]}}"
            ).materials[0];
            Assert::AreEqual(std::string("model.glb#0"), cut.opacityTexture, L"by its image", LINE_INFO());
            Assert::IsTrue(cut.opacityChannel == ImageChannel::Alpha, L"its alpha", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.6), cut.opacityThreshold, static_cast<Float>(1e-6),
                             L"which times the factor is the cutoff", LINE_INFO());
            Assert::AreEqual(One<Float>(), cut.opacity, L"opaque where it is", LINE_INFO());

            const auto opaque = withMaterial("{\"pbrMetallicRoughness\": {" + image + "}}").materials[0];
            Assert::IsTrue(opaque.opacityTexture.empty(), L"its alpha doesn't count", LINE_INFO());

            const auto blended = withMaterial("{\"alphaMode\": \"BLEND\", \"pbrMetallicRoughness\": {" + image + "}}");
            Assert::AreEqual(Half<Float>(), blended.materials[0].opacityThreshold, L"at a half", LINE_INFO());
            Assert::IsTrue(warns(blended, "in place of blending"), L"told", LINE_INFO());

            const auto glass = withMaterial(
                "{\"alphaMode\": \"BLEND\", \"pbrMetallicRoughness\": {\"baseColorFactor\": [1, 1, 1, 0.25]}}"
            );
            Assert::AreEqual(static_cast<Float>(0.25), glass.materials[0].opacity, L"lets light through", LINE_INFO());
            const auto clear = withMaterial(
                "{\"extensions\": {\"KHR_materials_transmission\": {\"transmissionFactor\": 1}}}"
            );
            Assert::AreEqual(Zero<Float>(), clear.materials[0].opacity, L"clear", LINE_INFO());

            // a material whose own alpha lies below its cutoff: nothing of it is there
            const Triangle triangle;
            assertFails(
                triangle.data.embedded(
                    triangle.mesh(", \"material\": 0") + Triangle::scene()
                    + ", \"materials\": [{\"alphaMode\": \"MASK\", \"pbrMetallicRoughness\": "
                      "{\"baseColorFactor\": [1, 1, 1, 0.25]}}]"
                ),
                L"no facet left", "no triangles"
            );
        }

        TEST_METHOD(placesTheTextureAsItsTransformSays)
        {
            // the second set of coordinates (which the file doesn't have: the first), scaled, turned and moved
            const Triangle triangle;
            const auto model = load(triangle.data.embedded(
                triangle.mesh(", \"material\": 0", ", \"TEXCOORD_1\": " + std::to_string(triangle.texCoords))
                + Triangle::scene()
                + ", \"materials\": [{\"pbrMetallicRoughness\": {\"baseColorTexture\": {\"index\": 0, \"extensions\": "
                  "{\"KHR_texture_transform\": {\"offset\": [0.5, 0.25], \"rotation\": 1.5707963267948966, "
                  "\"scale\": [2, 4], \"texCoord\": 1}}}}, \"emissiveFactor\": [1, 1, 1], \"emissiveTexture\": "
                  "{\"index\": 0}}], \"textures\": [{\"source\": 0}], \"images\": [{\"uri\": \"a.png\"}]"
            ));
            // the specification's: u' = cos u s - sin v t + offset, v' = sin u s + cos v t + offset, v downwards
            assertVector({0.5, 0.75, 0}, model.mesh.texCoords[0], L"moved");
            assertVector({0.5, 0.75 - 2, 0}, model.mesh.texCoords[1], L"u scaled and turned");
            assertVector({-0.5, 0.75, 0}, model.mesh.texCoords[2], L"v scaled and turned");
            Assert::IsTrue(warns(model, "first one's texture coordinates"), L"the emission's differ", LINE_INFO());
        }

        TEST_METHOD(namesItsMaterialsApart)
        {
            const Triangle triangle;
            const auto primitive = [&](const int material)
            {
                return "{\"attributes\": {\"POSITION\": 0}, \"material\": " + std::to_string(material) + "}";
            };
            const auto model = load(triangle.data.embedded(
                "\"meshes\": [{\"primitives\": [" + primitive(2) + ", " + primitive(0) + ", " + primitive(2) + "]}]"
                + Triangle::scene() + ", \"materials\": [{\"name\": \"a\"}, {\"name\": \"b\"}, {\"name\": \"a\"}]"
            ));
            Assert::AreEqual(ASizeT{2}, model.materials.size(), L"those its facets name", LINE_INFO());
            Assert::AreEqual(std::string("a"), model.materials[0].name, L"the first used", LINE_INFO());
            Assert::AreEqual(std::string("a (0)"), model.materials[1].name, L"by its index", LINE_INFO());
            Assert::IsTrue(model.mesh.materials == std::vector<std::string>{"a", "a (0)"}, L"alike", LINE_INFO());
            Assert::AreEqual(Two<UInt_32>(), model.mesh.facets[1].material, L"the second's", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), model.mesh.facets[2].material, L"the first's again", LINE_INFO());
        }

        TEST_METHOD(tellsWhatItLeavesOut)
        {
            const Triangle triangle;
            const auto model = load(triangle.data.embedded(
                "\"extensionsUsed\": [\"KHR_materials_clearcoat\", \"KHR_materials_ior\"], "
                "\"extensionsRequired\": [\"KHR_materials_clearcoat\"], \"skins\": [{\"joints\": [0]}], "
                "\"meshes\": [{\"primitives\": [{\"attributes\": {\"POSITION\": 0, \"COLOR_0\": 0}, \"targets\": "
                "[{}]}, "
                "{\"attributes\": {\"POSITION\": 0}, \"mode\": 1}]}]"
                + Triangle::scene("{\"mesh\": 0, \"skin\": 0, \"translation\": [5, 5, 5]}")
            ));
            assertVector({0, 0, 0}, cornerOf(model, 0, 0), L"a skinned mesh stays where it is");
            for (const auto* const of :
                 {"KHR_materials_clearcoat", "skin", "morph targets", "vertices' colours", "points and lines"})
            {
                Assert::IsTrue(warns(model, of), L"told", LINE_INFO());
            }
            Assert::IsFalse(warns(model, "KHR_materials_ior"), L"read", LINE_INFO());
        }

        TEST_METHOD(tangentsThatAreNoNumbersTellNothing)
        {
            const auto infinite = std::numeric_limits<float>::infinity();
            for (const auto broken : {infinite, std::numeric_limits<float>::quiet_NaN(), 0.0f})
            {
                Triangle triangle;
                triangle.tangents = triangle.data.floats("VEC4", {broken, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1});
                const auto model = load(triangle.data.embedded(
                    triangle.mesh(", \"material\": 0") + Triangle::scene()
                    + ", \"materials\": [{\"normalTexture\": {\"index\": 0}}], \"textures\": [{\"source\": 0}]"
                      ", \"images\": [{\"uri\": \"a.png\"}]"
                ));
                Assert::AreEqual(ASizeT{1}, model.tangents.size(), L"the triangle's", LINE_INFO());
                assertVector({0, 0, 0}, zeroW(model.tangents[0].v0), L"none");
                assertVector({1, 0, 0}, model.tangents[0].v1, L"as the file has it");
            }
        }

        TEST_METHOD(tellsWhichImagesItRepeatsAgainstTheirSampler)
        {
            const auto withSampler = [](const std::string& sampler)
            {
                const Triangle triangle;
                return load(triangle.data.embedded(
                    triangle.mesh(", \"material\": 0") + Triangle::scene()
                    + ", \"materials\": [{\"name\": \"paint\", \"pbrMetallicRoughness\": "
                      "{\"baseColorTexture\": {\"index\": 0}}}], \"textures\": [{\"source\": 0, \"sampler\": 0}], "
                      "\"images\": [{\"uri\": \"a.png\"}], \"samplers\": ["
                    + sampler + "]"
                ));
            };
            Assert::IsTrue(warns(withSampler("{\"wrapS\": 33071}"), "repeated"), L"clamped along u", LINE_INFO());
            Assert::IsTrue(warns(withSampler("{\"wrapT\": 33648}"), "repeated"), L"mirrored along v", LINE_INFO());
            Assert::IsFalse(warns(withSampler("{}"), "repeated"), L"repeated without one", LINE_INFO());
            Assert::IsFalse(warns(withSampler("{\"wrapS\": 10497}"), "repeated"), L"repeated", LINE_INFO());
        }

        TEST_METHOD(refusesWhatItCantRead)
        {
            const Triangle triangle;
            const auto& data = triangle.data;
            const auto mesh = triangle.mesh();
            const auto scene = Triangle::scene();
            assertFails("", L"empty");
            assertFails("not JSON", L"not JSON");
            assertFails("[]", L"no object");
            assertFails("{}", L"no version", "version");
            assertFails("{\"asset\": {\"version\": \"1.0\"}}", L"another version", "1.0");
            assertFails("{\"asset\": {\"version\": \"2.0\"}}", L"nothing in it", "no triangles");
            assertFails(
                data.embedded("\"extensionsRequired\": [\"KHR_draco_mesh_compression\"], " + mesh + scene),
                L"compressed", "KHR_draco_mesh_compression"
            );
            assertFails(data.embedded(mesh + Triangle::scene("{\"mesh\": 1}")), L"no such mesh", "mesh 1");
            assertFails(
                data.embedded(mesh + Triangle::scene("{\"mesh\": 0, \"children\": [0]}")), L"a circle", "node 0"
            );
            assertFails(data.embedded(mesh + Triangle::scene("{\"mesh\": 0, \"children\": [7]}")), L"no such node");
            assertFails(data.embedded(mesh + Triangle::scene("{\"mesh\": 0, \"scale\": [1, 1]}")), L"too short");
            assertFails(data.embedded(mesh + Triangle::scene("{\"mesh\": 0, \"scale\": [1, 1, 1e999]}")), L"too large");
            assertFails(data.json(mesh + scene, "missing.bin"), L"no such file", "missing.bin");
            assertFails(data.json(mesh + scene, "https://localhost/a.bin"), L"not from elsewhere");
            assertFails(data.json(mesh + scene, "C:/Windows/win.ini"), L"not from elsewhere");
            assertFails(data.json(mesh + scene, "%2Fwindows%2Fwin.ini"), L"not from elsewhere");
            assertFails(data.json(mesh + scene, "data:;base64,AAAA"), L"too short a buffer");
            assertFails(data.json(mesh + scene, "data:;base64,A*AA"), L"not base64", "base64");
            assertFails(data.json(mesh + scene, {}), L"no buffer");

            const auto with = [&](const std::string& accessor)
            {
                auto changed = data;
                changed.accessors.push_back(accessor);
                const auto index = std::to_string(changed.accessors.size() - 1);
                return changed.embedded(
                    "\"meshes\": [{\"primitives\": [{\"attributes\": {\"POSITION\": " + index + "}}]}]" + scene
                );
            };
            const auto described = [](const std::string& view, const std::string& count, const std::string& more = {})
            {
                return "{\"bufferView\": " + view + ", \"type\": \"VEC3\", \"componentType\": 5126, \"count\": " + count
                    + more + "}";
            };
            Assert::AreEqual(ASizeT{1}, load(with(described("0", "3"))).mesh.facets.size(), L"reads", LINE_INFO());
            assertFails(with(described("0", "4")), L"beyond its view");
            assertFails(with(described("0", "2147483648")), L"far beyond");
            assertFails(with(described("0", "-1")), L"a negative count");
            assertFails(with(described("0", "2.5")), L"no whole count");
            assertFails(with(described("0", "3", ", \"byteOffset\": 4")), L"moved beyond");
            assertFails(with(described("0", "3", ", \"byteOffset\": 18446744073709551615")), L"moved around");
            assertFails(with(described("99", "3")), L"no such view");
            assertFails(with("{\"type\": \"VEC3\", \"componentType\": 5126, \"count\": 3}"), L"no data");
            assertFails(
                with("{\"bufferView\": 0, \"type\": \"VEC2\", \"componentType\": 5126, \"count\": 3}"), L"pairs"
            );
            assertFails(
                with("{\"bufferView\": 0, \"type\": \"VEC3\", \"componentType\": 5130, \"count\": 3}"), L"doubles"
            );

            GltfData infinite;
            infinite.floats("VEC3", {0, 0, 0, 1, std::numeric_limits<float>::infinity(), 0, 0, 1, 0});
            assertFails(
                infinite.binary("\"meshes\": [{\"primitives\": [{\"attributes\": {\"POSITION\": 0}}]}]" + scene),
                L"no number", "finite"
            );
            auto outside = data;
            const auto corners = outside.indices({0, 1, 3});
            assertFails(
                outside.embedded(
                    "\"meshes\": [{\"primitives\": [{\"attributes\": {\"POSITION\": 0}, \"indices\": "
                    + std::to_string(corners) + "}]}]" + scene
                ),
                L"a vertex that isn't there", "vertex"
            );
        }

        TEST_METHOD(survivesDamagedFiles)
        {
            // cut off anywhere, and with bytes changed anywhere: whatever it makes of them, its facets name what is
            // there
            const Triangle triangle;
            const auto whole = triangle.data.binary(
                triangle.mesh(", \"material\": 0") + Triangle::scene()
                + ", \"materials\": [{\"normalTexture\": {\"index\": 0}}], \"textures\": [{\"source\": 0}], "
                  "\"images\": [{\"bufferView\": 0}]"
            );
            const TempFile file{".glb"};
            const auto check = [&file](const std::string& content)
            {
                writeBinary(file.str(), content);
                GltfModel model;
                std::string error;
                const auto loaded = loadGltf(file.str(), "model.glb", model, error);
                Assert::IsTrue(loaded == error.empty(), L"a reason where it fails", LINE_INFO());
                for (const auto& facet : model.mesh.facets)
                {
                    for (auto corner = 0; corner < 3; ++corner)
                    {
                        Assert::IsTrue(facet.positions[corner] < model.mesh.positions.size(), L"there", LINE_INFO());
                        Assert::IsTrue(
                            facet.normals[corner] == ObjFacet::None
                                || facet.normals[corner] < model.mesh.normals.size(),
                            L"there", LINE_INFO()
                        );
                    }
                    Assert::IsTrue(facet.material <= model.materials.size(), L"there", LINE_INFO());
                }
                std::vector<unsigned char> bytes;
                // (the file of the round before is kept while its size and time are the same: written within a tick
                // of the clock they may be)
                releaseGltfImageFile();
                static_cast<void>(loadGltfImage(file.str(), 0, {}, bytes, error));
            };
            for (std::size_t length = 0; length < whole.size(); length += 7)
            {
                check(whole.substr(0, length));
            }
            std::uint32_t state = 1;
            const auto next = [&state]
            {
                state = state * 1664525u + 1013904223u;
                return state >> 8;
            };
            for (auto round = 0; round < 1500; ++round)
            {
                auto damaged = whole;
                for (auto change = 0u; change <= next() % 3; ++change)
                {
                    // digits mostly, so that the JSON stays one and its numbers differ
                    const auto at = next() % damaged.size();
                    const auto isDigit = damaged[at] >= '0' && damaged[at] <= '9';
                    damaged[at] = static_cast<char>(isDigit ? '0' + next() % 10 : next());
                }
                check(damaged);
            }
        }

        TEST_METHOD(readsAnImagesBytes)
        {
            GltfData data;
            const auto view = data.view({1, 2, 3, 4, 5});
            const TempFile file{".glb"};
            const TempFile beside{".png"};
            writeBinary(beside.str(), "beside");
            writeBinary(
                file.str(), data.binary(
                                "\"images\": [{\"bufferView\": " + std::to_string(view)
                                + "}, {\"uri\": \"data:image/png;base64,AQID\"}, "
                                  "{\"uri\": \""
                                + beside.path.filename().string() + "\"}, {\"uri\": \"folder/fallback.png\"}, {}]"
                            )
            );
            const auto folder = std::filesystem::temp_directory_path()
                / ("raytracing_test_images_" + std::to_string(reinterpret_cast<std::uintptr_t>(&file)));
            std::filesystem::create_directories(folder);
            writeBinary((folder / "fallback.png").string(), "there");
            const auto read = [&](const ASizeT image, const std::string& imageFolder = {})
            {
                std::vector<unsigned char> bytes;
                std::string error;
                const auto loaded = loadGltfImage(file.str(), image, imageFolder, bytes, error);
                Assert::IsTrue(loaded == error.empty(), L"a reason where it fails", LINE_INFO());
                return loaded ? std::string(bytes.begin(), bytes.end()) : std::string{"none"};
            };
            Assert::AreEqual(std::string("\1\2\3\4\5"), read(0), L"of a buffer view", LINE_INFO());
            Assert::AreEqual(std::string("\1\2\3"), read(1), L"of a data URI", LINE_INFO());
            Assert::AreEqual(std::string("beside"), read(2), L"of a file beside it", LINE_INFO());
            Assert::AreEqual(std::string("none"), read(3), L"that isn't there", LINE_INFO());
            Assert::AreEqual(std::string("there"), read(3, folder.string() + "/"), L"but in the folder", LINE_INFO());
            Assert::AreEqual(std::string("none"), read(4), L"without data", LINE_INFO());
            Assert::AreEqual(std::string("none"), read(5), L"no such image", LINE_INFO());
            std::filesystem::remove(folder / "fallback.png");
            std::filesystem::remove(folder);
        }

        TEST_METHOD(readsAChangedFilesImagesAnew)
        {
            // the file is kept between its images: not one that was written again since
            const TempFile file{".gltf"};
            const auto read = [&]
            {
                std::vector<unsigned char> bytes;
                std::string error;
                Assert::IsTrue(loadGltfImage(file.str(), 0, {}, bytes, error), L"loads", LINE_INFO());
                return std::string(bytes.begin(), bytes.end());
            };
            const auto withImage = [](const std::string& base64)
            {
                return R"({"asset": {"version": "2.0"}, "images": [{"uri": "data:image/png;base64,)" + base64 + R"("}]})";
            };
            writeBinary(file.str(), withImage("AQID"));
            Assert::AreEqual(std::string("\1\2\3"), read(), L"the first", LINE_INFO());
            Assert::AreEqual(std::string("\1\2\3"), read(), L"again, from the kept file", LINE_INFO());
            writeBinary(file.str(), withImage("BAUGBwgJ"));
            Assert::AreEqual(std::string("\4\5\6\7\10\11"), read(), L"the new one", LINE_INFO());
            releaseGltfImageFile();
            Assert::AreEqual(std::string("\4\5\6\7\10\11"), read(), L"after a release", LINE_INFO());
            releaseGltfImageFile();
        }
    };
}
