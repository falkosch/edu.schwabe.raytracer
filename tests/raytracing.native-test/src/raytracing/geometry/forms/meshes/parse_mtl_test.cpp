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
            bool read{};
            std::vector<MeshMaterial> materials;
            std::string error;
        };

        ParsedMtl parseMtlText(const std::string& text)
        {
            ParsedMtl parsed;
            parsed.read = parseMTL(text, parsed.materials, parsed.error);
            return parsed;
        }

        void assertColor(const Float3& color, const double r, const double g, const double b, const wchar_t* const what)
        {
            Assert::IsTrue(
                allTrue(color == Float3{static_cast<Float>(r), static_cast<Float>(g), static_cast<Float>(b)}), what,
                LINE_INFO()
            );
        }

        void assertMtlRefused(const std::string& text, const wchar_t* const what)
        {
            const auto parsed = parseMtlText(text);
            Assert::IsFalse(parsed.read, what, LINE_INFO());
            Assert::IsFalse(parsed.error.empty(), L"the reason is told", LINE_INFO());
            Assert::IsTrue(parsed.materials.empty(), L"no materials of a file that doesn't read", LINE_INFO());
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
            Assert::IsTrue(parsed.read, L"every statement it takes", LINE_INFO());
            Assert::IsTrue(parsed.error.empty(), L"no error", LINE_INFO());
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
            Assert::IsTrue(parsed.read, L"a name alone", LINE_INFO());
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
            Assert::IsTrue(parsed.read, L"two materials", LINE_INFO());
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
            Assert::IsTrue(parsed.read, L"images with options", LINE_INFO());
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

        TEST_METHOD(refusesNumbersThatDontRead)
        {
            assertMtlRefused("newmtl a\nKd red\n", L"a colour that is no number");
            assertMtlRefused("newmtl a\nKd 1 0\n", L"a colour of two numbers");
            assertMtlRefused("newmtl a\nKe 1 0 x\n", L"a third channel that is no number");
            assertMtlRefused("newmtl a\nNs\n", L"Ns without a number");
            assertMtlRefused("newmtl a\nNi glass\n", L"Ni that is no number");
            assertMtlRefused("newmtl a\nd half\n", L"d that is no number");
            assertMtlRefused("newmtl a\nTr\n", L"Tr without a number");
            assertMtlRefused("newmtl a\nillum two\n", L"illum that is no number");
            assertMtlRefused("newmtl a\nPr rough\n", L"Pr that is no number");
            assertMtlRefused("newmtl a\nnewmtl b\nPm inf\n", L"Pm that isn't finite");
        }

        TEST_METHOD(anEmptyTextHasNoMaterials)
        {
            const auto parsed = parseMtlText("# nothing\n");
            Assert::IsTrue(parsed.read, L"reads", LINE_INFO());
            Assert::IsTrue(parsed.materials.empty(), L"no materials", LINE_INFO());
        }
    };
}
