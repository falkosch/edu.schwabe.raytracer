#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/parse_off.h>

#include <string>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        // What parseOFF gives for a text
        struct Parsed
        {
            bool read{};
            std::vector<Float4> vertices;
            std::vector<UInt3> facetIndices;
            std::string error;
        };

        Parsed parse(const std::string& text)
        {
            Parsed parsed;
            parsed.read = parseOFF(text, parsed.vertices, parsed.facetIndices, parsed.error);
            return parsed;
        }

        void assertVertex(const Float4& vertex, const double x, const double y, const double z)
        {
            Assert::IsTrue(
                allTrue(vertex == Float4{static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z),
                                         One<Float>()}),
                L"the vertex as written, w = 1", LINE_INFO()
            );
        }

        void assertFacet(const UInt3& indices, const UInt v0, const UInt v1, const UInt v2)
        {
            Assert::IsTrue(
                x(indices) == v0 && y(indices) == v1 && z(indices) == v2, L"the facet's vertices in their order",
                LINE_INFO()
            );
        }

        // The text doesn't read, for a reason, and leaves nothing behind
        void assertRefused(const std::string& text, const wchar_t* const what)
        {
            const auto parsed = parse(text);
            Assert::IsFalse(parsed.read, what, LINE_INFO());
            Assert::IsFalse(parsed.error.empty(), L"the reason is told", LINE_INFO());
            Assert::IsTrue(parsed.vertices.empty(), L"no vertices of a file that doesn't read", LINE_INFO());
            Assert::IsTrue(parsed.facetIndices.empty(), L"no facets of a file that doesn't read", LINE_INFO());
        }

        const std::string Square = "OFF\n4 2 0\n-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n3 0 1 2\n3 0 2 3\n";
    }

    TEST_CLASS(ParseOffTest)
    {
    public:
        TEST_METHOD(readsVerticesAndFacets)
        {
            const auto parsed = parse(Square);
            Assert::IsTrue(parsed.read, L"a square of two facets", LINE_INFO());
            Assert::IsTrue(parsed.error.empty(), L"no error", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, parsed.vertices.size(), L"vertices", LINE_INFO());
            Assert::AreEqual(ASizeT{2}, parsed.facetIndices.size(), L"facets", LINE_INFO());
            assertVertex(parsed.vertices[0], -1, -1, 0);
            assertVertex(parsed.vertices[2], 1, 1, 0);
            assertFacet(parsed.facetIndices[0], 0, 1, 2);
            assertFacet(parsed.facetIndices[1], 0, 2, 3);
        }

        TEST_METHOD(readsNumbersAsWritten)
        {
            // decimals, exponents, signs and a missing digit before or after the point, to the nearest value
            const auto parsed = parse(
                "OFF\n3 1 0\n0.1 -2.5e-3 +1.5\n.5 3. 1E2\n-0 16777217 1e-60\n3 0 1 2\n"
            );
            Assert::IsTrue(parsed.read, L"the numbers read", LINE_INFO());
            assertVertex(parsed.vertices[0], 0.1, -2.5e-3, 1.5);
            assertVertex(parsed.vertices[1], 0.5, 3, 100);
            // 1e-60 is too small for single precision: 0 there
            assertVertex(parsed.vertices[2], 0, 16777217, static_cast<double>(static_cast<Float>(1e-60)));
        }

        TEST_METHOD(skipsEmptyLinesCommentsAndWhatFollowsTheNumbers)
        {
            // Windows line ends, tabs, a comment line before the header and between the lines, comments and
            // colours after the numbers, no line end after the last facet
            const auto parsed = parse(
                "# a square\r\nOFF\r\n\r\n4 2 0 # counts\r\n\r\n-1 -1 0\r\n1\t-1\t0 0.5 0.5 0.5\r\n  1 1 0  \r\n"
                "# the last vertex\r\n-1 1 0\r\n\r\n3 0 1 2 255 0 0\r\n\t3  0 2 3"
            );
            Assert::IsTrue(parsed.read, L"reads around what isn't a number", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, parsed.vertices.size(), L"vertices", LINE_INFO());
            assertVertex(parsed.vertices[1], 1, -1, 0);
            assertVertex(parsed.vertices[3], -1, 1, 0);
            assertFacet(parsed.facetIndices[0], 0, 1, 2);
            assertFacet(parsed.facetIndices[1], 0, 2, 3);
        }

        TEST_METHOD(refusesATextWithoutHeaderOrCounts)
        {
            assertRefused("", L"an empty text");
            assertRefused("4 2 0\n-1 -1 0\n", L"no line OFF");
            assertRefused("OFF\n", L"no counts");
            assertRefused("OFF\nfour two\n", L"counts that are no numbers");
            assertRefused("OFF\n4\n", L"one count");
            assertRefused("OFF\n0 0 0\n", L"no vertices");
            assertRefused("OFF\n-4 2 0\n-1 -1 0\n", L"a negative count");
        }

        TEST_METHOD(refusesATruncatedText)
        {
            // the loader looped forever here: its next line never came
            assertRefused("OFF\n4 2 0\n-1 -1 0\n1 -1 0\n", L"ends among the vertices");
            assertRefused("OFF\n4 2 0\n-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n3 0 1 2\n", L"ends among the facets");
            assertRefused("OFF\n4 2 0\n-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n3 0 1 2\n\n\n", L"ends in empty lines");
            assertRefused("OFF\n4000000000 2 0\n-1 -1 0\n", L"more vertices than the text has room for");
            assertRefused("OFF\n4 4000000000 0\n-1 -1 0\n", L"more facets than the text has room for");
        }

        TEST_METHOD(refusesVerticesThatDontRead)
        {
            assertRefused("OFF\n3 1 0\n0 0 0\n1 0\n0 1 0\n3 0 1 2\n", L"a vertex of two numbers");
            assertRefused("OFF\n3 1 0\n0 0 0\n1 x 0\n0 1 0\n3 0 1 2\n", L"a vertex with a letter");
            assertRefused("OFF\n3 1 0\n0 0 0\n1 1e999 0\n0 1 0\n3 0 1 2\n", L"a vertex at infinity");
            assertRefused("OFF\n3 1 0\n0 0 0\n1 inf 0\n0 1 0\n3 0 1 2\n", L"a vertex written as infinity");
            assertRefused("OFF\n3 1 0\n0 0 0\n1 -inf 0\n0 1 0\n3 0 1 2\n", L"a vertex written as negative infinity");
            assertRefused("OFF\n3 1 0\n0 0 0\n1 nan 0\n0 1 0\n3 0 1 2\n", L"a vertex that is no number");
        }

        TEST_METHOD(refusesFacetsThatArentTrianglesOfTheVertices)
        {
            const std::string vertices = "OFF\n4 1 0\n-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n";
            assertRefused(vertices + "4 0 1 2 3\n", L"a quad");
            assertRefused(vertices + "3 0 1\n", L"a facet of two vertices");
            // the loader read the vertices of such facets beyond its list
            assertRefused(vertices + "3 0 1 4\n", L"a vertex beyond the last");
            assertRefused(vertices + "3 0 -1 2\n", L"a negative index");
            Assert::IsTrue(parse(vertices + "3 0 1 3\n").read, L"the last vertex is one", LINE_INFO());
        }
    };
}
