#include "raytracing_tests.h"

#include "cut_cube.h"

#include <raytracing/geometry/forms/form_facets.h>
#include <raytracing/geometry/forms/meshes/add_covered_parts.h>

#include <cmath>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        Float4 at(const double x, const double y, const double z = 0, const double w = 1)
        {
            return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), static_cast<Float>(w));
        }

        double areaOf(const Facet& facet)
        {
            return 0.5 * static_cast<double>(length3(cross3(facet.v1 - facet.v0, facet.v2 - facet.v0)));
        }

        double areaOf(const std::vector<Facet>& facets)
        {
            auto area = 0.0;
            for (const auto& facet : facets)
            {
                area += areaOf(facet);
            }
            return area;
        }

        // The lower left half of the square from 0 to 1, its texture coordinates its x and y
        const auto Corner = Facet{at(0, 0), at(1, 0), at(0, 1)};
        const auto CornerTexCoords = FacetTexCoords4{at(0, 0, 0, 0), at(1, 0, 0, 0), at(0, 1, 0, 0)};
        // the upper right half
        const auto Opposite = Facet{at(1, 1), at(0, 1), at(1, 0)};
        const auto OppositeTexCoords = FacetTexCoords4{at(1, 1, 0, 0), at(0, 1, 0, 0), at(1, 0, 0, 0)};

        std::vector<Facet> partsOf(const CutoutMask& mask, const double leastArea)
        {
            std::vector<Facet> parts;
            addCoveredParts(Corner, CornerTexCoords, mask, static_cast<Float>(leastArea), parts);
            addCoveredParts(Opposite, OppositeTexCoords, mask, static_cast<Float>(leastArea), parts);
            return parts;
        }
    }

    TEST_CLASS(AddCoveredPartsTest)
    {
    public:
        TEST_METHOD(aWholeFacetStaysAndACutOutOneGoes)
        {
            const CutoutMask everything(4, 4, std::vector<UInt_8>(16, UInt_8{255}));
            const auto whole = partsOf(everything, 0);
            Assert::AreEqual(Two<ASizeT>(), whole.size(), L"both as they are", LINE_INFO());
            Assert::IsTrue(
                allTrue(whole[0].v1 == Corner.v1) && allTrue(whole[1].v2 == Opposite.v2), L"the same corners",
                LINE_INFO()
            );
            const CutoutMask nothing(4, 4, std::vector<UInt_8>(16, UInt_8{0}));
            Assert::IsTrue(partsOf(nothing, 0).empty(), L"nothing left", LINE_INFO());
        }

        // A leaf: a disc of the radius 0.35 in the middle of a card
        TEST_METHOD(aLeafKeepsItsAreaAndItsOutline)
        {
            constexpr auto Size = 128;
            std::vector<UInt_8> opacities;
            for (auto row = 0; row < Size; ++row)
            {
                for (auto column = 0; column < Size; ++column)
                {
                    const auto distance = std::hypot((column + 0.5) / Size - 0.5, (row + 0.5) / Size - 0.5);
                    opacities.push_back(distance < 0.35 ? UInt_8{255} : UInt_8{0});
                }
            }
            const CutoutMask mask(Size, Size, opacities);
            const auto expected = 3.14159265358979323846 * 0.35 * 0.35;
            const auto fine = partsOf(mask, 0);
            Assert::AreEqual(expected, areaOf(fine), 0.01 * expected, L"the leaf's area", LINE_INFO());
            Assert::IsTrue(fine.size() < 2000, L"the inside by large parts", LINE_INFO());
            auto largest = 0.0;
            for (const auto& part : fine)
            {
                const auto middle = (part.v0 + part.v1 + part.v2) / Float4(static_cast<Float>(3));
                const auto away =
                    std::hypot(static_cast<double>(x(middle)) - 0.5, static_cast<double>(y(middle)) - 0.5);
                Assert::IsTrue(away < 0.36, L"on the leaf", LINE_INFO());
                Assert::IsTrue(z(cross3(part.v1 - part.v0, part.v2 - part.v0)) > Zero<Float>(), L"facing as the card",
                               LINE_INFO());
                largest = std::max(largest, areaOf(part));
            }
            Assert::IsTrue(largest > 0.005, L"large parts inside", LINE_INFO());
            // small cards: a few steps all the same
            const auto coarse = partsOf(mask, 10);
            Assert::IsTrue(coarse.size() < fine.size() / 3, L"fewer parts", LINE_INFO());
            Assert::AreEqual(expected, areaOf(coarse), 0.06 * expected, L"about the leaf's area", LINE_INFO());
        }

        TEST_METHOD(aMeshGivesTheFacetsThatItsCutoutsLeave)
        {
            for (const auto withTree : {false, true})
            {
                const auto cube = cutCube(withTree);
                Assert::AreEqual(6.0, areaOf(cube->getFacets()), 1e-4, L"the facets as they are", LINE_INFO());
                const auto covered = cube->getCoveredFacets();
                Assert::AreEqual(5.0, areaOf(covered), 0.02, L"two faces are halves", LINE_INFO());
                auto open = 0;
                for (const auto& facet : covered)
                {
                    const auto middle = (facet.v0 + facet.v1 + facet.v2) / Float4(static_cast<Float>(3));
                    const auto across = vectorization::abs(z(middle)) > static_cast<Float>(0.4999);
                    open += across && x(middle) < static_cast<Float>(-0.02) ? 1 : 0;
                }
                Assert::AreEqual(0, open, L"nothing where they are cut out", LINE_INFO());
                Assert::AreEqual(covered.size(), formFacets(*cube, 48).size(), L"as a form's facets too", LINE_INFO());

                cube->setCutout(1, nullptr);
                Assert::AreEqual(ASizeT{12}, cube->getCoveredFacets().size(), L"whole again", LINE_INFO());
            }
        }
    };
}
