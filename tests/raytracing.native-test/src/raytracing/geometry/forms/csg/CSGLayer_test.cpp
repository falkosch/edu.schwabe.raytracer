#include "raytracing_tests.h"

#include "../form_ray_checks.h"
#include "../meshes/cut_cube.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        TransformInfo placement(const Float3& translation, const Float3& scale = One<Float3>(),
                                const Float3& rotation = Zero<Float3>())
        {
            TransformInfo transform;
            transform.translation = translation;
            transform.scale = scale;
            transform.rotation = rotation;
            return transform;
        }

        Float3 at(const double x, const double y, const double z)
        {
            return Float3(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z));
        }

        Float4 point4(const double x, const double y, const double z)
        {
            return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>());
        }

        Float4 vector4(const double x, const double y, const double z)
        {
            return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>());
        }

        // An operand as both kinds of CSG take it, its form made anew for each
        struct Recipe
        {
            std::function<std::unique_ptr<const Form>()> form;
            TransformInfo transform;
            bool cutout;
        };

        Recipe sphereAt(const double x, const double y, const double z, const double radius, const bool cutout)
        {
            return Recipe{[] { return std::make_unique<Sphere>(); },
                          placement(at(x, y, z), Float3(static_cast<Float>(radius))), cutout};
        }

        Recipe boxOf(const Float4& minimum, const Float4& maximum, const bool cutout)
        {
            return Recipe{[=] { return std::make_unique<Box>(minimum, maximum); }, TransformInfo(), cutout};
        }

        std::unique_ptr<CSGLayer> layerOf(const std::vector<Recipe>& recipes)
        {
            std::vector<CSGLayerOperand> operands;
            operands.reserve(recipes.size());
            for (const auto& recipe : recipes)
            {
                operands.emplace_back(recipe.form(), recipe.transform, recipe.cutout);
            }
            return std::make_unique<CSGLayer>(std::move(operands));
        }

        // A balanced tree of unions of the recipes from begin to end
        CSGOperand unionOf(const std::vector<const Recipe*>& recipes, const ASizeT begin, const ASizeT end)
        {
            if (end - begin == 1)
            {
                return CSGOperand(recipes[begin]->form(), recipes[begin]->transform);
            }
            const auto middle = begin + (end - begin) / 2;
            return CSGOperand(std::make_unique<CSGNode>(
                CSGOperation::Union, unionOf(recipes, begin, middle), unionOf(recipes, middle, end)
            ));
        }

        // The same layer of CSG nodes: the positives' union without the cutouts' (at least two positives without
        // cutouts)
        std::unique_ptr<CSGNode> treeOf(const std::vector<Recipe>& recipes)
        {
            std::vector<const Recipe*> positives, cutouts;
            for (const auto& recipe : recipes)
            {
                (recipe.cutout ? cutouts : positives).push_back(&recipe);
            }
            if (cutouts.empty())
            {
                const auto middle = positives.size() / 2;
                return std::make_unique<CSGNode>(
                    CSGOperation::Union, unionOf(positives, 0, middle), unionOf(positives, middle, positives.size())
                );
            }
            return std::make_unique<CSGNode>(
                CSGOperation::Difference, unionOf(positives, 0, positives.size()),
                unionOf(cutouts, 0, cutouts.size())
            );
        }

        void assertNear(const Float expected, const Float actual, const std::wstring& message)
        {
            const auto tolerance = static_cast<Float>(2e-4) * (One<Float>() + std::abs(expected));
            Assert::AreEqual(expected, actual, tolerance, message.c_str(), LINE_INFO());
        }

        // The operands' placements differ by the way they are computed (a CSG node's by the inverse model matrix), so
        // that the hits differ in the last bits of their distances, more from far away: their normals differ by more
        // than that, by the more the smaller the operand (2e-3 on a sphere of radius 0.2 from 18 away). A wrong face,
        // a normal not flipped or not brought out of an operand's space differs by far more (rays that graze a
        // surface aren't compared)
        void assertSameNormal(const Float4& expected, const Float4& actual, const std::wstring& message)
        {
            Assert::AreEqual(Zero<Float>(), length3(expected - actual), static_cast<Float>(2e-2), message.c_str(),
                             LINE_INFO());
        }

        // Compares two forms by many rays: from around their bounds and inside them, of three lengths, either face
        // culled and none, and from their hits on in other directions; the nearest hits (distances and normals) and
        // the spans (where they are, apart from entries behind the start, and whether they are flipped)
        void assertSameForms(const Form& actual, const Form& expected)
        {
            const auto bounding = expected.getBounding();
            const auto center = Half<Float4>() * (bounding.minimum + bounding.maximum);
            const auto halfExtents = Half<Float4>() * (bounding.maximum - bounding.minimum);
            const auto reach = static_cast<Float>(3) * length3(halfExtents);
            std::mt19937 random(7);
            std::uniform_real_distribution<double> uniform(-1.0, 1.0);
            const auto randomPoint = [&]
            {
                return Float4(static_cast<Float>(uniform(random)), static_cast<Float>(uniform(random)),
                              static_cast<Float>(uniform(random)), Zero<Float>());
            };
            for (auto index = 0; index < 600; ++index)
            {
                const auto message = L"ray " + std::to_wstring(index);
                const auto target = oneW(center + halfExtents * randomPoint());
                const auto origin = index % 2 == 0 ? oneW(center + reach * normalize3(randomPoint()))
                                                   : oneW(center + halfExtents * randomPoint());
                const auto scale = index % 3 == 0   ? One<Float>()
                                   : index % 3 == 1 ? static_cast<Float>(0.25)
                                                    : static_cast<Float>(4);
                const auto direction = scale * normalize3(zeroW(target - origin));

                FacetIntersection expectedHit{}, actualHit{};
                for (const auto orientation : {-1, 0, 1})
                {
                    const auto cast =
                        orientation == 0 ? rayCast(origin, direction) : culledRayCast(origin, direction, orientation);
                    const auto expectedDistance = expected.findNearestIntersection(cast, nullptr, expectedHit);
                    const auto actualDistance = actual.findNearestIntersection(cast, nullptr, actualHit);
                    const auto culled = message + L", orientation " + std::to_wstring(orientation);
                    assertNear(expectedDistance, actualDistance, culled);
                    if (expectedDistance < cast.maxDistance &&
                        std::abs(dot3(normalize3(direction), expectedHit.surfaceNormal)) > static_cast<Float>(0.1))
                    {
                        const auto describe = [](const Float4& v)
                        {
                            return L" (" + std::to_wstring(x(v)) + L", " + std::to_wstring(y(v)) + L", "
                                + std::to_wstring(z(v)) + L")";
                        };
                        assertSameNormal(expectedHit.surfaceNormal, actualHit.surfaceNormal,
                                         culled + L" at " + std::to_wstring(expectedDistance) + L"/"
                                             + std::to_wstring(actualDistance) + describe(expectedHit.surfaceNormal)
                                             + describe(actualHit.surfaceNormal) + describe(origin)
                                             + describe(direction) + describe(expectedHit.msVertex));
                    }
                }

                SpanList expectedSpans, actualSpans;
                expected.findSpans(rayCast(origin, direction), expectedSpans);
                actual.findSpans(rayCast(origin, direction), actualSpans);
                Assert::AreEqual(expectedSpans.count, actualSpans.count, (message + L": spans").c_str(), LINE_INFO());
                for (auto span = ASizeT{0}; span < expectedSpans.count; ++span)
                {
                    const auto& [expectedEntry, expectedExit] = expectedSpans.spans[span];
                    const auto& [actualEntry, actualExit] = actualSpans.spans[span];
                    if (expectedEntry.distance >= Zero<Float>())
                    {
                        assertNear(expectedEntry.distance, actualEntry.distance, message + L": entry");
                        Assert::AreEqual(expectedEntry.flipped, actualEntry.flipped, message.c_str(), LINE_INFO());
                    }
                    else
                    {
                        Assert::IsTrue(actualEntry.distance < Zero<Float>(), message.c_str(), LINE_INFO());
                    }
                    assertNear(expectedExit.distance, actualExit.distance, message + L": exit");
                    Assert::AreEqual(expectedExit.flipped, actualExit.flipped, message.c_str(), LINE_INFO());
                }

                // from the hit on, on its surface (each form's own)
                const auto first = rayCast(origin, direction);
                if (!(expected.findNearestIntersection(first, nullptr, expectedHit) < first.maxDistance))
                {
                    continue;
                }
                (void)actual.findNearestIntersection(first, nullptr, actualHit);
                const auto onwards = scale * normalize3(randomPoint());
                if (std::abs(dot3(onwards, expectedHit.surfaceNormal)) < static_cast<Float>(0.1) * scale)
                {
                    continue;
                }
                for (const auto orientation : {-1, 0, 1})
                {
                    FacetIntersection expectedNext{}, actualNext{};
                    const auto expectedDistance = expected.findNearestIntersection(
                        rayCastFromHit(expectedHit, onwards, orientation), nullptr, expectedNext
                    );
                    const auto actualDistance = actual.findNearestIntersection(
                        rayCastFromHit(actualHit, onwards, orientation), nullptr, actualNext
                    );
                    assertNear(expectedDistance, actualDistance, message + L", from its hit");
                }
            }
        }

        // The paper's test models in small: a box with spheres on top (a union), the box without them, and the box
        // without a grid of spheres that overlap each other
        std::vector<Recipe> spheresOnTop(const bool cutout)
        {
            std::vector<Recipe> recipes{boxOf(point4(-2, -0.5, -2), point4(2, 0.5, 2), false)};
            for (auto i = 0; i < 4; ++i)
            {
                for (auto k = 0; k < 4; ++k)
                {
                    recipes.push_back(sphereAt(-1.5 + i, 0.5, -1.5 + k, 0.35 + 0.03 * i, cutout));
                }
            }
            return recipes;
        }

        std::vector<Recipe> overlappingCutouts()
        {
            std::vector<Recipe> recipes{boxOf(point4(-2, -1, -2), point4(2, 1, 2), false)};
            for (auto i = 0; i < 5; ++i)
            {
                for (auto j = 0; j < 3; ++j)
                {
                    for (auto k = 0; k < 5; ++k)
                    {
                        recipes.push_back(sphereAt(-1.6 + 0.8 * i, -0.7 + 0.7 * j, -1.6 + 0.8 * k, 0.45, true));
                    }
                }
            }
            return recipes;
        }

        // Signed distances in double precision (iq's)
        double sphere(const double x, const double y, const double z, const double radius)
        {
            return std::sqrt(x * x + y * y + z * z) - radius;
        }

        double box(const double x, const double y, const double z, const double hx, const double hy, const double hz)
        {
            const auto qx = std::abs(x) - hx;
            const auto qy = std::abs(y) - hy;
            const auto qz = std::abs(z) - hz;
            const auto ox = std::max(qx, 0.0);
            const auto oy = std::max(qy, 0.0);
            const auto oz = std::max(qz, 0.0);
            return std::sqrt(ox * ox + oy * oy + oz * oz) + std::min(std::max(qx, std::max(qy, qz)), 0.0);
        }
    }

    TEST_CLASS(CSGLayerTest)
    {
    public:
        TEST_METHOD(isTheUnionOfItsPositives)
        {
            const auto recipes = spheresOnTop(false);
            assertSameForms(*layerOf(recipes), *treeOf(recipes));
        }

        TEST_METHOD(takesItsCutoutsAway)
        {
            const auto recipes = spheresOnTop(true);
            assertSameForms(*layerOf(recipes), *treeOf(recipes));
        }

        TEST_METHOD(takesOverlappingCutoutsAway)
        {
            const auto recipes = overlappingCutouts();
            assertSameForms(*layerOf(recipes), *treeOf(recipes));
        }

        TEST_METHOD(matchesTheSignedDistance)
        {
            const auto layer = layerOf(spheresOnTop(true));
            assertMatchesSignedDistance(*layer, [](const double x, const double y, const double z)
            {
                auto holes = 1e9;
                for (auto i = 0; i < 4; ++i)
                {
                    for (auto k = 0; k < 4; ++k)
                    {
                        holes = std::min(holes, sphere(x + 1.5 - i, y - 0.5, z + 1.5 - k, 0.35 + 0.03 * i));
                    }
                }
                return std::max(box(x, y, z, 2, 0.5, 2), -holes);
            });
        }

        TEST_METHOD(borrowsAMeshForItsOperands)
        {
            // cubes cut out of a plate, all of them one cube mesh (of half size 0.5), as boxes are; one turned
            const auto cube = Mesh::buildCubeMesh(
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
            );
            std::vector<CSGLayerOperand> meshes, boxes;
            for (auto* operands : {&meshes, &boxes})
            {
                operands->emplace_back(std::make_unique<Box>(point4(-2, -0.5, -2), point4(2, 0.5, 2)), TransformInfo(),
                                       false);
            }
            for (auto i = 0; i < 3; ++i)
            {
                for (auto k = 0; k < 3; ++k)
                {
                    const auto turn = i == 1 && k == 1 ? at(0, 30, 0) : Zero<Float3>();
                    const auto position = at(-1.2 + 1.2 * i, 0.5, -1.2 + 1.2 * k);
                    meshes.emplace_back(cube.get(), placement(position, Float3(static_cast<Float>(0.6)), turn), true);
                    boxes.emplace_back(std::make_unique<Box>(),
                                       placement(position, Float3(static_cast<Float>(0.3)), turn), true);
                }
            }
            assertSameForms(CSGLayer(std::move(meshes)), CSGLayer(std::move(boxes)));
        }

        // A cut-out part of an operand's surface isn't seen: the ray goes on to what lies behind it
        TEST_METHOD(aMeshOperandsCutoutsShowWhatLiesBehind)
        {
            const auto down = [](const double px)
            {
                return rayCast(point4(px, 0.1, 5), -OneZ<Float4>());
            };
            const auto assertDistance = [](const double expected, const CSGLayer& layer, const RayCast& cast,
                                           const wchar_t* const what)
            {
                Assert::AreEqual(static_cast<Float>(expected), nearestDistance(layer, cast), static_cast<Float>(1e-4),
                                 what, LINE_INFO());
            };
            for (const auto withTree : {false, true})
            {
                const auto cube = cutCube(withTree);
                const auto layerOf = [&](const bool meshFirst, const bool boxToo, const bool subtracted)
                {
                    std::vector<CSGLayerOperand> operands;
                    const auto addMesh = [&]
                    {
                        operands.emplace_back(
                            cube.get(), placement(subtracted ? at(0, 0, 0.8) : at(0, 0, 0)), subtracted
                        );
                    };
                    if (meshFirst)
                    {
                        addMesh();
                    }
                    if (boxToo)
                    {
                        operands.emplace_back(
                            std::make_unique<Box>(),
                            placement(at(0, 0, 0), Float3(subtracted ? One<Float>() : Half<Float>())), false
                        );
                    }
                    if (!meshFirst)
                    {
                        addMesh();
                    }
                    return CSGLayer(std::move(operands));
                };
                const auto alone = layerOf(true, false, false);
                assertDistance(4.5, alone, down(0.25), L"the front face where it is there");
                assertDistance(100, alone, down(-0.25), L"through both faces where they are cut out");
                for (const auto meshFirst : {false, true})
                {
                    assertDistance(4.5, layerOf(meshFirst, true, false), down(-0.25), L"a box of the same faces");
                    const auto cut = layerOf(meshFirst, true, true);
                    assertDistance(4.7, cut, down(0.25), L"the cut's floor at z = 0.3");
                    assertDistance(6, cut, down(-0.25), L"through its hole: the box's far side");
                }
            }
        }

        TEST_METHOD(placesItsOperandsEachWay)
        {
            // as it is, moved and scaled alike, turned (a torus on its side), stretched and mirrored (scaled alike by a
            // negative factor, which turns its normals around)
            const std::vector<Recipe> recipes{
                boxOf(point4(-2, -1, -1), point4(2, 1, 1), false),
                Recipe{[] { return std::make_unique<Sphere>(point4(1.5, 1, 0), static_cast<Float>(0.6)); },
                       TransformInfo(), true},
                sphereAt(-1.5, -1, 0.2, 0.7, true),
                Recipe{[] { return std::make_unique<Torus>(static_cast<Float>(0.2)); },
                       placement(at(0, 0, 1), Float3(static_cast<Float>(0.8)), at(90, 0, 0)), true},
                Recipe{[] { return std::make_unique<Sphere>(); }, placement(at(0, -1, -1), at(1.2, 0.4, 0.5)), true},
                Recipe{[] { return std::make_unique<Sphere>(); },
                       placement(at(0.8, 0.2, -0.7), Float3(static_cast<Float>(-0.4))), true},
            };
            const auto layer = layerOf(recipes);
            const auto operands = layer->getOperands();
            Assert::IsFalse(operands[1].isPlaced(), L"as it is", LINE_INFO());
            Assert::IsTrue(operands[2].isPlaced() && !operands[2].hasMatrices(), L"moved and scaled", LINE_INFO());
            Assert::IsTrue(operands[3].hasMatrices(), L"turned", LINE_INFO());
            Assert::IsTrue(operands[4].hasMatrices(), L"stretched", LINE_INFO());
            Assert::IsTrue(operands[5].hasMatrices(), L"mirrored", LINE_INFO());
            assertSameForms(*layer, *treeOf(recipes));
        }

        TEST_METHOD(startsInsideAPositiveACutoutOrBoth)
        {
            const std::vector<Recipe> recipes{
                boxOf(point4(-2, -1, -1), point4(2, 1, 1), false),
                sphereAt(1, 0, 0, 0.5, true),
                sphereAt(3, 0, 0, 0.5, false),
            };
            const auto layer = layerOf(recipes);
            // in the box: the hole's near wall, which the ray leaves the box through, its normal turned into the hole
            const auto inBox = nearestHit(*layer, rayCast(point4(-1, 0, 0), OneX<Float4>()));
            Assert::AreEqual(static_cast<Float>(0.5), x(inBox.msVertex), static_cast<Float>(1e-5), L"the hole's wall",
                             LINE_INFO());
            assertDirection(OneX<Float4>(), inBox.surfaceNormal, L"turned into the hole");
            // in the hole: its far wall, which faces into the hole
            const auto inHole = nearestHit(*layer, rayCast(point4(1, 0, 0), OneX<Float4>()));
            Assert::AreEqual(static_cast<Float>(1.5), x(inHole.msVertex), static_cast<Float>(1e-5), L"far wall",
                             LINE_INFO());
            assertDirection(-OneX<Float4>(), inHole.surfaceNormal, L"into the hole");
            // in the positive sphere outside the box: its far side
            Assert::AreEqual(static_cast<Float>(0.5), nearestDistance(*layer, rayCast(point4(3, 0, 0), OneX<Float4>())),
                             static_cast<Float>(1e-5), L"the sphere's far side", LINE_INFO());
            assertSameForms(*layer, *treeOf(recipes));
        }

        TEST_METHOD(touchingAndCoincidentSurfacesAreNoSurface)
        {
            const std::vector<Recipe> recipes{
                boxOf(point4(-2, -1, -1), point4(2, 1, 1), false),
                // two cutouts that touch at x = 0
                boxOf(point4(-1, -0.5, -0.5), point4(0, 0.5, 0.5), true),
                boxOf(point4(0, -0.5, -0.5), point4(1, 0.5, 0.5), true),
                // a hole through the box, its caps in the box's faces
                Recipe{[] { return std::make_unique<CappedCone>(One<Float>(), One<Float>()); },
                       placement(at(1.5, 0, 0), at(0.3, 1, 0.3)), true},
            };
            const auto layer = layerOf(recipes);
            // through both cutouts: from the first one's wall at x = -1 to the second one's at x = 1
            const auto cast = rayCast(point4(-0.5, 0, 0), OneX<Float4>());
            Assert::AreEqual(static_cast<Float>(1.5), nearestDistance(*layer, cast), static_cast<Float>(1e-5),
                             L"the far wall, not where they touch", LINE_INFO());
            // down the hole: through the box, met by nothing
            Assert::AreEqual(static_cast<Float>(100),
                             nearestDistance(*layer, rayCast(point4(1.5, 3, 0), -OneY<Float4>())),
                             L"through the hole", LINE_INFO());
            const auto tree = treeOf(recipes);
            Assert::AreEqual(nearestDistance(*tree, cast), nearestDistance(*layer, cast), L"as the tree",
                             LINE_INFO());
        }

        TEST_METHOD(aHoleAsDeepAsItsPlateIsOpenFromEveryDirection)
        {
            // the hole's ends lie in the plate's faces: the rays cross both a few eps apart, either way round
            const auto plateAt = placement(at(0, 0, 0), at(1, 0.15, 1));
            const auto holeAt = placement(at(0.25, 0, 0.25), at(0.15, 0.15, 0.15));
            const auto hole = [] { return std::make_unique<CappedCone>(One<Float>(), One<Float>()); };
            const auto layer = layerOf({
                Recipe{[] { return std::make_unique<Box>(); }, plateAt, false},
                Recipe{hole, holeAt, true},
            });
            const CSGNode node(
                CSGOperation::Difference, CSGOperand(std::make_unique<Box>(), plateAt), CSGOperand(hole(), holeAt)
            );
            auto layerHits = 0;
            auto nodeHits = 0;
            for (auto i = 0; i < 20; ++i)
            {
                for (auto j = 0; j < 20; ++j)
                {
                    // in through the upper end, out through the lower one, off the wall
                    const auto in = 0.37 * i;
                    const auto out = 0.53 * j + 1.0;
                    const auto top = point4(0.25 + 0.13 * std::cos(in) * (i + 1) / 20, 0.15,
                                            0.25 + 0.13 * std::sin(in) * (i + 1) / 20);
                    const auto bottom = point4(0.25 + 0.13 * std::cos(out) * (j + 1) / 20, -0.15,
                                               0.25 + 0.13 * std::sin(out) * (j + 1) / 20);
                    const auto direction = normalize3(zeroW(bottom - top));
                    const auto cast = rayCast(top - direction * Float4(static_cast<Float>(3 + 2.5 * j)), direction);
                    layerHits += nearestDistance(*layer, cast) < static_cast<Float>(100) ? 1 : 0;
                    nodeHits += nearestDistance(node, cast) < static_cast<Float>(100) ? 1 : 0;
                }
            }
            Assert::AreEqual(0, layerHits, L"the layer", LINE_INFO());
            Assert::AreEqual(0, nodeHits, L"the node", LINE_INFO());

            // from far away and all around, also at its wall: as a hole that reaches beyond the faces
            const auto longHoleAt = placement(at(0.25, 0, 0.25), at(0.15, 0.3, 0.15));
            const auto longLayer = layerOf({
                Recipe{[] { return std::make_unique<Box>(); }, plateAt, false},
                Recipe{hole, longHoleAt, true},
            });
            auto different = 0;
            for (auto i = 0; i < 2000; ++i)
            {
                const auto target = point4(0.25 + 0.3 * std::cos(2.4 * i) * (i % 50) / 50, 0.1 * std::sin(0.7 * i),
                                           0.25 + 0.3 * std::sin(2.4 * i) * (i % 50) / 50);
                const auto direction = normalize3(vector4(std::cos(1.1 * i) * std::sin(0.013 * i + 0.2),
                                                          -std::cos(0.013 * i + 0.2),
                                                          std::sin(1.1 * i) * std::sin(0.013 * i + 0.2)));
                const auto cast = rayCast(target - direction * Float4(static_cast<Float>(40)), direction);
                const auto expected = nearestDistance(*longLayer, cast);
                different += std::abs(nearestDistance(*layer, cast) - expected) > static_cast<Float>(1e-3) ? 1 : 0;
            }
            Assert::AreEqual(0, different, L"as a longer hole", LINE_INFO());
        }

        TEST_METHOD(glassSeenFromInsideShowsItsBackFaces)
        {
            const auto layer = layerOf(spheresOnTop(true));
            // a refracted ray inside the material, under a hole: up to the hole's wall, which it leaves through
            const auto up = vector4(0, 1, 0);
            const auto distance = nearestDistance(*layer, culledRayCast(point4(-1.5, 0, -1.5), up, 1));
            Assert::AreEqual(static_cast<Float>(0.15), distance, static_cast<Float>(1e-5), L"the hole's wall",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(100),
                             nearestDistance(*layer, culledRayCast(point4(-1.5, 0, -1.5), up, -1)),
                             L"no front face ahead", LINE_INFO());
        }

        TEST_METHOD(looksOnBeyondTheEventsItHolds)
        {
            // 70 spheres around one center: their far sides wait until the ray has met all of them, more than the
            // sweep holds. Seen from outside with its front faces culled, the outermost one's lies beyond those.
            std::vector<Recipe> recipes;
            for (auto index = 0; index < 70; ++index)
            {
                recipes.push_back(sphereAt(0, 0, 0, 1.0 + 0.005 * index, false));
            }
            const auto layer = layerOf(recipes);
            const auto from = point4(-3, 0, 0);
            Assert::AreEqual(static_cast<Float>(4.345), nearestDistance(*layer, culledRayCast(from, OneX<Float4>(), 1)),
                             static_cast<Float>(1e-5), L"the outermost far side", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.655), nearestDistance(*layer, rayCast(from, OneX<Float4>())),
                             static_cast<Float>(1e-5), L"the outermost near side", LINE_INFO());
            SpanList spans;
            layer->findSpans(rayCast(from, OneX<Float4>()), spans);
            Assert::IsTrue(spans.knownUntil < Infinity<Float>(), L"known as far as its events", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, spans.count, L"the inside up to there", LINE_INFO());
        }

        TEST_METHOD(surfacesThatTouchInOtherLeavesAreNoSurface)
        {
            // a row of 40 boxes side by side, in many leaves of the tree: a ray along it from inside leaves it at its
            // end alone, though where two boxes touch the one's exit may come before the other's leaf is met
            std::vector<Recipe> recipes;
            for (auto index = 0; index < 40; ++index)
            {
                recipes.push_back(boxOf(point4(0.1 * index, -1, -1), point4(0.1 * (index + 1), 1, 1), false));
            }
            const auto layer = layerOf(recipes);
            std::mt19937 random(3);
            std::uniform_real_distribution<double> uniform(-1.0, 1.0);
            for (auto index = 0; index < 500; ++index)
            {
                const auto from = point4(0.05 + 0.04 * uniform(random), 0.5 * uniform(random), 0.5 * uniform(random));
                const auto direction = normalize3(vector4(1, 0.1 * uniform(random), 0.1 * uniform(random)));
                const auto expected = (static_cast<Float>(4) - x(from)) / x(direction);
                Assert::AreEqual(
                    expected, nearestDistance(*layer, rayCast(from, direction)), static_cast<Float>(1e-4),
                    L"the row's end", LINE_INFO()
                );
            }
        }

        TEST_METHOD(nestsWithNodesBothWays)
        {
            // a countersunk hole: a cylinder and a cone in a node, as a cutout
            const auto countersink = []
            {
                return std::make_unique<CSGNode>(
                    CSGOperation::Union,
                    CSGOperand(std::make_unique<CappedCone>(One<Float>(), One<Float>()),
                               placement(at(0, 0, 0), at(0.2, 1.5, 0.2))),
                    CSGOperand(std::make_unique<CappedCone>(static_cast<Float>(0.2), static_cast<Float>(0.5)),
                               placement(at(0, 0.8, 0), at(1, 0.25, 1)))
                );
            };
            std::vector<Recipe> recipes{boxOf(point4(-2, -1, -1), point4(2, 1, 1), false)};
            for (auto index = 0; index < 3; ++index)
            {
                recipes.push_back(Recipe{countersink, placement(at(-1.2 + 1.2 * index, 0, 0)), true});
            }
            const auto layer = layerOf(recipes);
            Assert::AreEqual(ASizeT{2 + 1}, layer->getOperandBits(), L"its index's and the nodes'", LINE_INFO());
            assertSameForms(*layer, *treeOf(recipes));

            // the layer as an operand of a node, cut by a sphere
            const auto cut = [](std::unique_ptr<const Form> form)
            {
                return std::make_unique<CSGNode>(
                    CSGOperation::Intersection, CSGOperand(std::move(form)),
                    CSGOperand(std::make_unique<Sphere>(), placement(at(0.5, 0, 0), Float3(static_cast<Float>(1.6))))
                );
            };
            const auto recipesOnTop = spheresOnTop(true);
            assertSameForms(*cut(layerOf(recipesOnTop)), *cut(treeOf(recipesOnTop)));
        }

        TEST_METHOD(holdsManyOperands)
        {
            std::vector<Recipe> recipes{boxOf(point4(-4, -0.25, -4), point4(4, 0.25, 4), false)};
            for (auto i = 0; i < 16; ++i)
            {
                for (auto k = 0; k < 16; ++k)
                {
                    recipes.push_back(sphereAt(-3.75 + 0.5 * i, 0, -3.75 + 0.5 * k, 0.2, true));
                }
            }
            const auto layer = layerOf(recipes);
            Assert::AreEqual(ASizeT{9}, layer->getOperandBits(), L"the index of 257 operands", LINE_INFO());
            Assert::IsTrue(layer->getTree()->leaves.size() > 16, L"leaves of a few operands", LINE_INFO());
            assertSameForms(*layer, *treeOf(recipes));
        }

        TEST_METHOD(isBoundedByItsPositivesAndCountsAllFaces)
        {
            const auto recipes = spheresOnTop(true);
            const auto layer = layerOf(recipes);
            const auto tree = treeOf(recipes);
            const auto bounding = layer->getBounding();
            Assert::IsTrue(allTrue(bounding.minimum == tree->getBounding().minimum), L"the box's minimum", LINE_INFO());
            Assert::IsTrue(allTrue(bounding.maximum == tree->getBounding().maximum), L"the box's maximum", LINE_INFO());
            Assert::AreEqual(tree->getFaceCount(), layer->getFaceCount(), L"the box's and the spheres'", LINE_INFO());
            Assert::IsTrue(layer->isSolid() && !layer->isInfinite(), L"a finite solid", LINE_INFO());

            const auto onlyCutouts = layerOf({sphereAt(0, 0, 0, 1, true)});
            Assert::AreEqual(static_cast<Float>(100),
                             nearestDistance(*onlyCutouts, rayCast(point4(-3, 0, 0), OneX<Float4>())),
                             L"nothing to cut from", LINE_INFO());
            const auto none = layerOf({});
            Assert::AreEqual(static_cast<Float>(100), nearestDistance(*none, rayCast(point4(-3, 0, 0), OneX<Float4>())),
                             L"no operands", LINE_INFO());
        }

        TEST_METHOD(namesTheMaterialOfTheOperandItsHitLiesOn)
        {
            // the plate with holes, its first hole's sphere in material 2
            std::vector<CSGLayerOperand> operands;
            for (const auto& recipe : spheresOnTop(true))
            {
                operands.emplace_back(recipe.form(), recipe.transform, recipe.cutout);
            }
            operands[1].setMaterial(Two<UInt_32>());
            const CSGLayer layer(std::move(operands));
            const auto materialAt = [&](const double x, const double z)
            {
                return nearestHit(layer, rayCast(point4(x, 3, z), -OneY<Float4>())).material;
            };
            Assert::AreEqual(Two<UInt_32>(), materialAt(-1.5, -1.5), L"the first hole's", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), materialAt(-1.5, -0.5), L"the second hole's: none", LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), materialAt(-1, -1), L"the plate's: none", LINE_INFO());
        }

        TEST_METHOD(theSpansOfAMaterialsPartAreItsPositivesWithoutTheCutouts)
        {
            // unit spheres at x = -0.5 and 0.5, the second in material 1, without a sphere of radius 0.25 at x = 1; a
            // ray along x from -5
            std::vector<CSGLayerOperand> operands;
            for (const auto& recipe :
                 {sphereAt(-0.5, 0, 0, 1, false), sphereAt(0.5, 0, 0, 1, false), sphereAt(1, 0, 0, 0.25, true)})
            {
                operands.emplace_back(recipe.form(), recipe.transform, recipe.cutout);
            }
            operands[1].setMaterial(One<UInt_32>());
            const CSGLayer layer(std::move(operands));
            const auto spans = [&](const UInt_32 material)
            {
                SpanList list;
                layer.findMaterialSpans(rayCast(point4(-5, 0, 0), OneX<Float4>()), material, Zero<UInt_32>(), list);
                return list;
            };
            const auto isSpan = [](const Span& span, const double entry, const double exit)
            {
                Assert::AreEqual(static_cast<Float>(entry), span.entry.distance, static_cast<Float>(1e-4), L"entry",
                                 LINE_INFO());
                Assert::AreEqual(static_cast<Float>(exit), span.exit.distance, static_cast<Float>(1e-4), L"exit",
                                 LINE_INFO());
            };
            const auto own = spans(Zero<UInt_32>());
            Assert::AreEqual(ASizeT{1}, own.count, L"the first sphere", LINE_INFO());
            isSpan(own.spans[0], 3.5, 5.5);
            const auto other = spans(One<UInt_32>());
            Assert::AreEqual(ASizeT{2}, other.count, L"the second sphere around the cutout", LINE_INFO());
            isSpan(other.spans[0], 4.5, 5.75);
            isSpan(other.spans[1], 6.25, 6.5);
            Assert::IsTrue(spans(Two<UInt_32>()).empty(), L"no operand's", LINE_INFO());
        }

        TEST_METHOD(itsHitsAreTheOperandsForms)
        {
            const auto layer = layerOf(spheresOnTop(true));
            // from above into the first hole: its bottom, the sphere's surface
            const auto hit = nearestHit(*layer, rayCast(point4(-1.5, 3, -1.5), -OneY<Float4>()));
            Assert::IsTrue(hit.node == &layer->getOperands()[1].getForm(), L"the first hole's sphere", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.15), y(hit.msVertex), static_cast<Float>(1e-5), L"its bottom",
                             LINE_INFO());
            assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up, out of the material");
        }
    };
}
