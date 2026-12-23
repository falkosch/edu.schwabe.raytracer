#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/parse_obj.h>

#include <string>

namespace raytracer::test
{
    namespace
    {
        // What parseOBJ gives for a text
        struct ParsedObj
        {
            bool read{};
            ObjModel model;
            std::string error;
        };

        ParsedObj parseObjText(const std::string& text)
        {
            ParsedObj parsed;
            parsed.read = parseOBJ(text, parsed.model, parsed.error);
            return parsed;
        }

        void assertCorners(
            const std::array<UInt, 3>& corners, const UInt first, const UInt second, const UInt third,
            const wchar_t* const what
        )
        {
            Assert::IsTrue(corners[0] == first && corners[1] == second && corners[2] == third, what, LINE_INFO());
        }

        // The text doesn't read, for a reason, and leaves nothing behind
        void assertObjRefused(const std::string& text, const wchar_t* const what)
        {
            const auto parsed = parseObjText(text);
            Assert::IsFalse(parsed.read, what, LINE_INFO());
            Assert::IsFalse(parsed.error.empty(), L"the reason is told", LINE_INFO());
            Assert::IsTrue(parsed.model.positions.empty(), L"no positions of a file that doesn't read", LINE_INFO());
            Assert::IsTrue(parsed.model.facets.empty(), L"no facets of a file that doesn't read", LINE_INFO());
            Assert::IsTrue(parsed.model.materials.empty(), L"no materials of a file that doesn't read", LINE_INFO());
        }

        constexpr auto None = ObjFacet::None;

        const std::string ObjSquare = "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n";
    }

    TEST_CLASS(ParseObjTest)
    {
    public:
        TEST_METHOD(readsPositionsTextureCoordinatesNormalsAndFaces)
        {
            const auto parsed = parseObjText(
                ObjSquare + "vt 0 0\nvt 1 0\nvt 1 1\nvn 0 0 2\nf 1/1/1 2/2/1 3/3/1\n"
            );
            Assert::IsTrue(parsed.read, L"a triangle with everything", LINE_INFO());
            Assert::IsTrue(parsed.error.empty(), L"no error", LINE_INFO());
            const auto& model = parsed.model;
            Assert::AreEqual(ASizeT{4}, model.positions.size(), L"positions", LINE_INFO());
            Assert::IsTrue(
                allTrue(model.positions[1] == Float4{One<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()}),
                L"a position as written, w = 1", LINE_INFO()
            );
            Assert::AreEqual(ASizeT{3}, model.texCoords.size(), L"texture coordinates", LINE_INFO());
            Assert::IsTrue(
                allTrue(model.texCoords[2] == Float4{One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()}),
                L"texture coordinates as written", LINE_INFO()
            );
            Assert::AreEqual(ASizeT{1}, model.normals.size(), L"normals", LINE_INFO());
            Assert::IsTrue(
                allTrue(model.normals[0] == Float4{Zero<Float>(), Zero<Float>(), Two<Float>(), Zero<Float>()}),
                L"a normal as written (any length), w = 0", LINE_INFO()
            );
            Assert::AreEqual(ASizeT{1}, model.facets.size(), L"facets", LINE_INFO());
            assertCorners(model.facets[0].positions, 0, 1, 2, L"positions from 1");
            assertCorners(model.facets[0].texCoords, 0, 1, 2, L"texture coordinates from 1");
            assertCorners(model.facets[0].normals, 0, 0, 0, L"normals from 1");
            Assert::AreEqual(Zero<UInt_32>(), model.facets[0].material, L"no material", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), model.facets[0].smoothingGroup, L"no smoothing group", LINE_INFO());
        }

        TEST_METHOD(readsCornersWithoutTextureCoordinatesOrNormals)
        {
            const auto parsed = parseObjText(ObjSquare + "vt 0 0\nvn 0 0 1\nf 1 2 3\nf 1/1 2/1 3/1\nf 1//1 2//1 4//1\n");
            Assert::IsTrue(parsed.read, L"the three shorter forms of a corner", LINE_INFO());
            const auto& facets = parsed.model.facets;
            Assert::AreEqual(ASizeT{3}, facets.size(), L"facets", LINE_INFO());
            assertCorners(facets[0].texCoords, None, None, None, L"v: no texture coordinates");
            assertCorners(facets[0].normals, None, None, None, L"v: no normals");
            assertCorners(facets[1].texCoords, 0, 0, 0, L"v/vt: texture coordinates");
            assertCorners(facets[1].normals, None, None, None, L"v/vt: no normals");
            assertCorners(facets[2].texCoords, None, None, None, L"v//vn: no texture coordinates");
            assertCorners(facets[2].normals, 0, 0, 0, L"v//vn: normals");
            assertCorners(facets[2].positions, 0, 1, 3, L"v//vn: positions");
        }

        TEST_METHOD(splitsPolygonsIntoFans)
        {
            const auto parsed = parseObjText(ObjSquare + "v 0 2 0\nf 1 2 3 5 4\n");
            Assert::IsTrue(parsed.read, L"a pentagon", LINE_INFO());
            const auto& facets = parsed.model.facets;
            Assert::AreEqual(ASizeT{3}, facets.size(), L"three triangles", LINE_INFO());
            assertCorners(facets[0].positions, 0, 1, 2, L"the first triangle");
            assertCorners(facets[1].positions, 0, 2, 4, L"the second triangle, around the first corner");
            assertCorners(facets[2].positions, 0, 4, 3, L"the third triangle");
        }

        TEST_METHOD(countsNegativeIndicesBackFromTheLastOne)
        {
            // the face names the three positions before it, the next face those before that one
            const auto parsed = parseObjText("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\nv 0 0 1\nf -1 -2 -4\n");
            Assert::IsTrue(parsed.read, L"relative indices", LINE_INFO());
            assertCorners(parsed.model.facets[0].positions, 0, 1, 2, L"the last three");
            assertCorners(parsed.model.facets[1].positions, 3, 2, 0, L"back from the fourth");
        }

        TEST_METHOD(namesTheMaterialsInTheOrderOfTheirFirstUse)
        {
            const auto parsed = parseObjText(
                ObjSquare + "mtllib my materials.mtl\nf 1 2 3\nusemtl wood\nf 1 2 3\nusemtl dark steel\nf 1 2 3\n"
                            "usemtl wood\nf 1 3 4\nusemtl\nf 1 3 4\n"
            );
            Assert::IsTrue(parsed.read, L"faces of materials", LINE_INFO());
            const auto& model = parsed.model;
            Assert::AreEqual(ASizeT{2}, model.materials.size(), L"two materials", LINE_INFO());
            Assert::AreEqual(std::string("wood"), model.materials[0], L"the first", LINE_INFO());
            Assert::AreEqual(std::string("dark steel"), model.materials[1], L"a name with a blank", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, model.libraries.size(), L"one library", LINE_INFO());
            Assert::AreEqual(std::string("my materials.mtl"), model.libraries[0], L"its name with a blank", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), model.facets[0].material, L"before the first usemtl: none", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), model.facets[1].material, L"the first material", LINE_INFO());
            Assert::AreEqual(Two<UInt_32>(), model.facets[2].material, L"the second material", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), model.facets[3].material, L"the first again", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), model.facets[4].material, L"usemtl without a name: none", LINE_INFO());
        }

        TEST_METHOD(readsSmoothingGroups)
        {
            const auto parsed = parseObjText(ObjSquare + "f 1 2 3\ns 2\nf 1 2 3\ns off\nf 1 2 3\ns 1\nf 1 2 3\ns 0\nf 1 2 3\n");
            Assert::IsTrue(parsed.read, L"faces of smoothing groups", LINE_INFO());
            const auto& facets = parsed.model.facets;
            Assert::AreEqual(Zero<UInt_32>(), facets[0].smoothingGroup, L"none to start with", LINE_INFO());
            Assert::AreEqual(Two<UInt_32>(), facets[1].smoothingGroup, L"s 2", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), facets[2].smoothingGroup, L"s off", LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), facets[3].smoothingGroup, L"s 1", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), facets[4].smoothingGroup, L"s 0", LINE_INFO());
        }

        TEST_METHOD(skipsCommentsEmptyLinesAndOtherStatements)
        {
            // Windows line ends, tabs, objects, groups, lines, a third texture coordinate, colours after a position,
            // no line end after the last face
            const auto parsed = parseObjText(
                "# a square\r\no square\r\n\r\ng side\r\nv -1 -1 0 1 0 0\r\nv\t1 -1 0 # a comment\r\nv 1 1 0\r\n"
                "v -1 1 0\r\nvt 0.5\r\nvt 0.25 0.75 0\r\nl 1 2\r\nvp 0 0\r\n  f 1/1 2/2 3/1  \r\n\tf 1 3 4"
            );
            Assert::IsTrue(parsed.read, L"reads around what it doesn't take", LINE_INFO());
            const auto& model = parsed.model;
            Assert::AreEqual(ASizeT{4}, model.positions.size(), L"positions", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, model.facets.size(), L"facets", LINE_INFO());
            Assert::IsTrue(
                allTrue(model.texCoords[0] == Float4{Half<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}),
                L"one texture coordinate: the second is 0", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(
                    model.texCoords[1]
                    == Float4{static_cast<Float>(0.25), static_cast<Float>(0.75), Zero<Float>(), Zero<Float>()}
                ),
                L"a third texture coordinate is skipped", LINE_INFO()
            );
            assertCorners(model.facets[1].positions, 0, 2, 3, L"the last face");
        }

        TEST_METHOD(refusesWhatDoesntRead)
        {
            assertObjRefused("", L"an empty text");
            assertObjRefused(ObjSquare, L"no faces");
            assertObjRefused("v 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", L"a position of two numbers");
            assertObjRefused("v 0 0 nan\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", L"a position that is no number");
            assertObjRefused(ObjSquare + "vt u v\nf 1 2 3\n", L"texture coordinates that are no numbers");
            assertObjRefused(ObjSquare + "vn 0 1\nf 1 2 3\n", L"a normal of two numbers");
            assertObjRefused(ObjSquare + "f 1 2\n", L"a face of two corners");
            assertObjRefused(ObjSquare + "f 1 2 5\n", L"a position that isn't there");
            assertObjRefused(ObjSquare + "f 1 2 0\n", L"the index 0");
            assertObjRefused(ObjSquare + "f 1 2 -5\n", L"a position before the first");
            assertObjRefused(ObjSquare + "f 1/1 2/1 3/1\n", L"texture coordinates that aren't there");
            assertObjRefused(ObjSquare + "f 1//1 2//1 3//1\n", L"a normal that isn't there");
            assertObjRefused(ObjSquare + "f 1 2 x\n", L"a corner that is no number");
            assertObjRefused(ObjSquare + "f 1 2 3x\n", L"a corner that goes on after its number");
            assertObjRefused("f 1 2 3\n" + ObjSquare, L"a face before its positions");
        }
    };
}
