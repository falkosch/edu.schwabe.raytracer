#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/parse_mtl.h>

#include <string>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        // What parseMTL gives for a text
        struct ParsedMtl
        {
            std::vector<MeshMaterial> materials;
            std::vector<std::string> warnings;
        };

        ParsedMtl parseMtlText(const std::string& text)
        {
            ParsedMtl parsed;
            parsed.materials = parseMTL(text, parsed.warnings);
            return parsed;
        }

        void assertColor(const Float3& color, const double r, const double g, const double b, const wchar_t* const what)
        {
            Assert::IsTrue(
                allTrue(color == Float3{static_cast<Float>(r), static_cast<Float>(g), static_cast<Float>(b)}), what,
                LINE_INFO()
            );
        }

        // One statement is skipped, with a warning that names it, and the material keeps the defaults and its opacity
        void assertStatementSkipped(const std::string& statement, const wchar_t* const what)
        {
            const auto parsed = parseMtlText("newmtl a\n" + statement + "\nmap_Kd wood.png\n");
            Assert::AreEqual(ASizeT{1}, parsed.warnings.size(), what, LINE_INFO());
            const auto name = "the " + statement.substr(0, statement.find(' ')) + " of its material 'a'";
            Assert::IsTrue(parsed.warnings[0].starts_with(name), L"the warning names it", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, parsed.materials.size(), L"the material stays", LINE_INFO());
            const auto& material = parsed.materials[0];
            assertColor(material.diffuse, 0.8, 0.8, 0.8, L"the default colour");
            assertColor(material.emission, 0, 0, 0, L"no emission");
            Assert::AreEqual(One<Float>(), material.opacity, L"opaque", LINE_INFO());
            Assert::AreEqual(2, material.illumination, L"illum 2", LINE_INFO());
            Assert::IsFalse(
                material.shininess || material.ior || material.roughness || material.metallic, L"no number", LINE_INFO()
            );
            Assert::AreEqual(std::string("wood.png"), material.diffuseTexture, L"the statement after it", LINE_INFO());
        }
    }

    TEST_CLASS(ParseMtlTest)
    {
    public:
        TEST_METHOD(readsAMaterialsStatements)
        {
            const auto parsed = parseMtlText(
                "newmtl dark wood\nKd 0.5 0.25 0.125\nKs 0.5\nKe 4 2 0.5\nNs 250\nNi 1.45\nd 0.5\nillum 7\nPr 0.25\n"
                "Pm 1\nmap_Kd wood.png\nmap_Ke glow.jpg\nmap_Pr rough.png\n"
            );
            Assert::IsTrue(parsed.warnings.empty(), L"every statement it takes", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, parsed.materials.size(), L"one material", LINE_INFO());
            const auto& material = parsed.materials[0];
            Assert::AreEqual(std::string("dark wood"), material.name, L"a name with a blank", LINE_INFO());
            assertColor(material.diffuse, 0.5, 0.25, 0.125, L"Kd");
            assertColor(material.specular, 0.5, 0.5, 0.5, L"Ks of one number: all three");
            assertColor(material.emission, 4, 2, 0.5, L"Ke");
            Assert::AreEqual(static_cast<Float>(250), material.shininess.value_or(NegativeOne<Float>()), L"Ns", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.45), material.ior.value_or(NegativeOne<Float>()), L"Ni", LINE_INFO());
            Assert::AreEqual(Half<Float>(), material.opacity, L"d", LINE_INFO());
            Assert::AreEqual(7, material.illumination, L"illum", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), material.roughness.value_or(NegativeOne<Float>()), L"Pr", LINE_INFO());
            Assert::AreEqual(One<Float>(), material.metallic.value_or(NegativeOne<Float>()), L"Pm", LINE_INFO());
            Assert::AreEqual(std::string("wood.png"), material.diffuseTexture, L"map_Kd", LINE_INFO());
            Assert::AreEqual(std::string("glow.jpg"), material.emissionTexture, L"map_Ke", LINE_INFO());
            Assert::AreEqual(std::string("rough.png"), material.roughnessTexture, L"map_Pr", LINE_INFO());
        }

        TEST_METHOD(aMaterialWithoutStatementsHasTheDefaults)
        {
            const auto parsed = parseMtlText("newmtl plain\n");
            Assert::IsTrue(parsed.warnings.empty(), L"a name alone", LINE_INFO());
            const auto& material = parsed.materials[0];
            assertColor(material.diffuse, 0.8, 0.8, 0.8, L"a grey");
            assertColor(material.specular, 0, 0, 0, L"no specular colour");
            assertColor(material.emission, 0, 0, 0, L"no emission");
            Assert::IsFalse(material.shininess.has_value(), L"no Ns", LINE_INFO());
            Assert::IsFalse(material.ior.has_value(), L"no Ni", LINE_INFO());
            Assert::IsFalse(material.roughness.has_value(), L"no Pr", LINE_INFO());
            Assert::IsFalse(material.metallic.has_value(), L"no Pm", LINE_INFO());
            Assert::AreEqual(One<Float>(), material.opacity, L"opaque", LINE_INFO());
            Assert::AreEqual(2, material.illumination, L"illum 2", LINE_INFO());
            Assert::IsTrue(material.diffuseTexture.empty(), L"no image", LINE_INFO());
        }

        TEST_METHOD(readsSeveralMaterialsAndSkipsWhatItDoesntTake)
        {
            // statements before the first material, Windows line ends, comments, statements it doesn't take
            const auto parsed = parseMtlText(
                "# Blender MTL File\r\nKd 1 0 0\r\n\r\nnewmtl first\r\nKa 1 1 1\r\nKd 0.25 0.5 1 # blue\r\nTf 1 1 1\r\n"
                "map_Bump -bm 0.3 bump.png\r\nPs 0\r\n\r\nnewmtl second\r\n\tTr 0.25\r\naniso 0\r\n"
            );
            Assert::IsTrue(parsed.warnings.empty(), L"two materials", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, parsed.materials.size(), L"two materials", LINE_INFO());
            Assert::AreEqual(std::string("first"), parsed.materials[0].name, L"the first", LINE_INFO());
            assertColor(parsed.materials[0].diffuse, 0.25, 0.5, 1, L"its own Kd, not the one before it");
            Assert::AreEqual(std::string("second"), parsed.materials[1].name, L"the second", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.75), parsed.materials[1].opacity, L"Tr is 1 - d", LINE_INFO());
            assertColor(parsed.materials[1].diffuse, 0.8, 0.8, 0.8, L"the second has its own defaults");
        }

        TEST_METHOD(anImagesNameFollowsItsOptions)
        {
            const auto parsed = parseMtlText(
                "newmtl a\nmap_Kd -s 2 2 2 -o 0.5 0 -blendu on -mm 0 1 textures\\my wood.png\n"
                "newmtl b\nmap_Kd -clamp on -s 4 2k_wood.jpg\nnewmtl c\nmap_Kd -o 1 1 1 7.png\nnewmtl d\nmap_Kd\n"
            );
            Assert::AreEqual(
                ASizeT{3}, parsed.warnings.size(), L"a warning for each image that -o or -s would place elsewhere",
                LINE_INFO()
            );
            Assert::AreEqual(
                std::string("textures\\my wood.png"), parsed.materials[0].diffuseTexture,
                L"after -s, -o, -blendu and -mm, with its folder and a blank", LINE_INFO()
            );
            Assert::AreEqual(
                std::string("2k_wood.jpg"), parsed.materials[1].diffuseTexture,
                L"a name that starts with a number isn't the option's", LINE_INFO()
            );
            Assert::AreEqual(
                std::string("7.png"), parsed.materials[2].diffuseTexture, L"after three numbers comes the name",
                LINE_INFO()
            );
            Assert::IsTrue(parsed.materials[3].diffuseTexture.empty(), L"no name: no image", LINE_INFO());
        }

        TEST_METHOD(readsTheOpacityImageAndItsChannel)
        {
            const auto parsed = parseMtlText(
                "newmtl leaf\nmap_d leaf_alpha.png\n"
                "newmtl red\nmap_d -imfchan r packed.png\n"
                "newmtl green\nmap_d -imfchan g -clamp on textures/my leaf.png\n"
                "newmtl blue\nmap_d -s 2 2 -imfchan b packed.png\n"
                "newmtl matte\nmap_d -imfchan m leaf.png\n"
                "newmtl luminance\nmap_d -imfchan l leaf.jpg\n"
                "newmtl other\nmap_d -imfchan z leaf.png\n"
            );
            Assert::AreEqual(ASizeT{1}, parsed.warnings.size(), L"the channel it doesn't know", LINE_INFO());
            Assert::AreEqual(ASizeT{7}, parsed.materials.size(), L"the materials", LINE_INFO());
            const auto& materials = parsed.materials;
            Assert::AreEqual(std::string("leaf_alpha.png"), materials[0].opacityTexture, L"map_d", LINE_INFO());
            Assert::IsTrue(materials[0].opacityChannel == ImageChannel::All, L"no channel named", LINE_INFO());
            Assert::AreEqual(std::string("packed.png"), materials[1].opacityTexture, L"after -imfchan", LINE_INFO());
            Assert::IsTrue(materials[1].opacityChannel == ImageChannel::Red, L"r", LINE_INFO());
            Assert::AreEqual(
                std::string("textures/my leaf.png"), materials[2].opacityTexture,
                L"after the options, with its folder and a blank", LINE_INFO()
            );
            Assert::IsTrue(materials[2].opacityChannel == ImageChannel::Green, L"g", LINE_INFO());
            Assert::AreEqual(std::string("packed.png"), materials[3].opacityTexture, L"after -s", LINE_INFO());
            Assert::IsTrue(materials[3].opacityChannel == ImageChannel::Blue, L"b, after another option", LINE_INFO());
            Assert::IsTrue(materials[4].opacityChannel == ImageChannel::Alpha, L"m: the matte", LINE_INFO());
            Assert::IsTrue(materials[5].opacityChannel == ImageChannel::Luminance, L"l", LINE_INFO());
            Assert::AreEqual(std::string("leaf.jpg"), materials[5].opacityTexture, L"its image", LINE_INFO());
            Assert::IsTrue(materials[6].opacityChannel == ImageChannel::All, L"a channel it doesn't know", LINE_INFO());
            Assert::AreEqual(std::string("leaf.png"), materials[6].opacityTexture, L"the name all the same", LINE_INFO());
            for (const auto& material : materials)
            {
                Assert::AreEqual(One<Float>(), material.opacity, L"d stays opaque", LINE_INFO());
                Assert::IsTrue(material.roughnessChannel == ImageChannel::All, L"not the roughness's", LINE_INFO());
                Assert::IsTrue(material.diffuseTexture.empty(), L"not the diffuse image", LINE_INFO());
            }
        }

        TEST_METHOD(readsTheRoughnessImagesChannel)
        {
            const auto parsed = parseMtlText(
                "newmtl packed\nmap_Pr -imfchan g orm.png\nmap_Pm -imfchan b orm.png\nmap_Kd -imfchan b colour.png\n"
                "newmtl plain\nmap_Pr rough.png\n"
                "newmtl red\nmap_Pr -imfchan r orm.png\nnewmtl blue\nmap_Pr -imfchan b orm.png\n"
            );
            Assert::IsTrue(parsed.warnings.empty(), L"roughness images", LINE_INFO());
            const auto& materials = parsed.materials;
            Assert::AreEqual(std::string("orm.png"), materials[0].roughnessTexture, L"after -imfchan", LINE_INFO());
            Assert::IsTrue(materials[0].roughnessChannel == ImageChannel::Green, L"g", LINE_INFO());
            Assert::AreEqual(std::string("orm.png"), materials[0].metallicTexture, L"map_Pm", LINE_INFO());
            Assert::IsTrue(materials[0].metallicChannel == ImageChannel::Blue, L"its own channel", LINE_INFO());
            Assert::IsTrue(materials[1].metallicTexture.empty(), L"no map_Pm", LINE_INFO());
            Assert::AreEqual(
                std::string("colour.png"), materials[0].diffuseTexture, L"map_Kd's name after the option it skips",
                LINE_INFO()
            );
            Assert::IsTrue(materials[0].opacityChannel == ImageChannel::All, L"not the opacity's", LINE_INFO());
            Assert::IsTrue(materials[1].roughnessChannel == ImageChannel::All, L"as the image is", LINE_INFO());
            Assert::IsTrue(materials[2].roughnessChannel == ImageChannel::Red, L"r", LINE_INFO());
            Assert::IsTrue(materials[3].roughnessChannel == ImageChannel::Blue, L"b", LINE_INFO());
        }

        TEST_METHOD(readsTheNormalMapByAnyOfItsStatements)
        {
            const auto parsed = parseMtlText(
                "newmtl a\nmap_Bump -bm 0.3 bump.png\nnewmtl b\nmap_bump brick_normal.png\n"
                "newmtl c\nbump -bm 2 -s 1 1 1 textures\\my normal.jpg\nnewmtl d\nnorm -bm 0 normal.png\n"
                "newmtl e\nnorm -bm strong normal.png\nnewmtl f\nnorm -clamp on -bm -1.5 normal.png\n"
            );
            Assert::IsTrue(parsed.warnings.empty(), L"normal maps", LINE_INFO());
            const auto& materials = parsed.materials;
            Assert::AreEqual(ASizeT{6}, materials.size(), L"the materials", LINE_INFO());
            Assert::AreEqual(std::string("bump.png"), materials[0].normalTexture, L"map_Bump", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3), materials[0].normalStrength, L"-bm", LINE_INFO());
            Assert::AreEqual(std::string("brick_normal.png"), materials[1].normalTexture, L"map_bump", LINE_INFO());
            Assert::AreEqual(One<Float>(), materials[1].normalStrength, L"1 without -bm", LINE_INFO());
            Assert::AreEqual(
                std::string("textures\\my normal.jpg"), materials[2].normalTexture, L"bump, after its options",
                LINE_INFO()
            );
            Assert::AreEqual(Two<Float>(), materials[2].normalStrength, L"-bm before another option", LINE_INFO());
            Assert::AreEqual(std::string("normal.png"), materials[3].normalTexture, L"norm", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), materials[3].normalStrength, L"-bm 0", LINE_INFO());
            Assert::AreEqual(
                std::string("normal.png"), materials[4].normalTexture, L"after a multiplier that doesn't read",
                LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), materials[4].normalStrength, L"which leaves it at 1", LINE_INFO());
            Assert::AreEqual(std::string("normal.png"), materials[5].normalTexture, L"after -clamp and -bm", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-1.5), materials[5].normalStrength, L"a negative one", LINE_INFO());
            for (const auto& material : materials)
            {
                Assert::IsTrue(material.opacityTexture.empty(), L"no opacity image", LINE_INFO());
                Assert::IsTrue(material.diffuseTexture.empty(), L"no diffuse image", LINE_INFO());
            }
        }

        TEST_METHOD(aMaterialWithoutMapsHasNone)
        {
            const auto parsed = parseMtlText("newmtl plain\nKd 1 0 0\nmap_Kd wood.png\nmap_Pr rough.png\n");
            Assert::IsTrue(parsed.warnings.empty(), L"reads", LINE_INFO());
            const auto& material = parsed.materials[0];
            Assert::IsTrue(material.opacityTexture.empty(), L"no opacity image", LINE_INFO());
            Assert::IsTrue(material.opacityChannel == ImageChannel::All, L"nor its channel", LINE_INFO());
            Assert::IsTrue(material.normalTexture.empty(), L"no normal map", LINE_INFO());
            Assert::AreEqual(One<Float>(), material.normalStrength, L"a strength of 1", LINE_INFO());
            Assert::IsTrue(material.roughnessChannel == ImageChannel::All, L"the roughness as the image is", LINE_INFO());
        }

        TEST_METHOD(eachMaterialKeepsItsOwnMaps)
        {
            const auto parsed = parseMtlText(
                "newmtl leaves\nmap_d -imfchan m leaves.png\nnorm -bm 0.5 leaves_normal.png\nmap_Pr -imfchan g orm.png\n"
                "newmtl bark\nmap_Kd bark.png\n"
            );
            Assert::IsTrue(parsed.warnings.empty(), L"reads", LINE_INFO());
            Assert::AreEqual(std::string("leaves.png"), parsed.materials[0].opacityTexture, L"the first's", LINE_INFO());
            Assert::AreEqual(
                std::string("leaves_normal.png"), parsed.materials[0].normalTexture, L"the first's", LINE_INFO()
            );
            Assert::AreEqual(Half<Float>(), parsed.materials[0].normalStrength, L"the first's", LINE_INFO());
            const auto& bark = parsed.materials[1];
            Assert::IsTrue(bark.opacityTexture.empty() && bark.normalTexture.empty(), L"none of them", LINE_INFO());
            Assert::IsTrue(
                bark.opacityChannel == ImageChannel::All && bark.roughnessChannel == ImageChannel::All,
                L"nor their channels", LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), bark.normalStrength, L"its own default", LINE_INFO());
        }

        TEST_METHOD(skipsStatementsWhoseNumbersDontRead)
        {
            assertStatementSkipped("Kd red", L"a colour that is no number");
            assertStatementSkipped("Kd 1 0", L"a colour of two numbers");
            assertStatementSkipped("Kd spectral wood.rfl", L"a colour as a spectrum's file");
            assertStatementSkipped("Kd xyz 0.4 0.4 0.4", L"a colour in XYZ");
            assertStatementSkipped("Ke 1 0 x", L"a third channel that is no number");
            assertStatementSkipped("Ns", L"Ns without a number");
            assertStatementSkipped("Ni glass", L"Ni that is no number");
            assertStatementSkipped("d half", L"d that is no number");
            assertStatementSkipped("Tr", L"Tr without a number");
            assertStatementSkipped("illum two", L"illum that is no number");
            assertStatementSkipped("Pr rough", L"Pr that is no number");
            assertStatementSkipped("Pm inf", L"Pm that isn't finite");
        }

        TEST_METHOD(readsAHalosOpacity)
        {
            const auto parsed = parseMtlText("newmtl a\nd -halo 0.25\n");
            Assert::IsTrue(parsed.warnings.empty(), L"reads", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), parsed.materials[0].opacity, L"seen head-on", LINE_INFO());
        }

        TEST_METHOD(anEmptyTextHasNoMaterials)
        {
            const auto parsed = parseMtlText("# nothing\n");
            Assert::IsTrue(parsed.warnings.empty(), L"reads", LINE_INFO());
            Assert::IsTrue(parsed.materials.empty(), L"no materials", LINE_INFO());
        }
    };
}
