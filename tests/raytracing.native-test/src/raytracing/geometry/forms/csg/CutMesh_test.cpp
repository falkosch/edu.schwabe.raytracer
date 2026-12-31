#include "raytracing_tests.h"

#include "../form_ray_checks.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CutMesh.h>
#include <raytracing/geometry/forms/landscape/generate_landscape.h>
#include <raytracing/geometry/forms/landscape/ground_at.h>
#include <raytracing/geometry/forms/landscape/level_clearings.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <random>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        constexpr auto SiteHeight = static_cast<Float>(0.75);

        // Hills around a level site of 3 x 3
        [[nodiscard]] std::unique_ptr<Mesh> hills(const UInt_32 seed)
        {
            LandscapeParameters parameters;
            parameters.seed = seed;
            parameters.size = Float2(static_cast<Float>(10));
            parameters.height = Two<Float>();
            parameters.erosion = Zero<Float>();
            parameters.resolution = 48;
            LevelClearing site;
            for (const auto& [px, pz] : {std::pair{-1.5, -1.5}, {1.5, -1.5}, {1.5, 1.5}, {-1.5, 1.5}})
            {
                site.outline.emplace_back(static_cast<Float>(px), static_cast<Float>(pz));
            }
            site.height = SiteHeight;
            parameters.clearings = {site};
            auto ground = generateGround(parameters);
            static_cast<void>(levelClearings(ground, parameters.clearings));
            return Mesh::buildLandscapeMesh(
                ground, parameters.depth, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }

        [[nodiscard]] TransformInfo placed(
            const double x, const double y, const double z, const Float3& scale, const double turn = 0
        )
        {
            TransformInfo transform;
            transform.translation = Float3(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z));
            transform.scale = scale;
            transform.rotation = Float3(static_cast<Float>(turn), Zero<Float>(), Zero<Float>());
            return transform;
        }

        [[nodiscard]] Float3 sizes(const double x, const double y, const double z)
        {
            return Float3(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z));
        }

        // A pit whose walls have a material, a tunnel through all of it along z, a cellar and a ball that overlaps it
        [[nodiscard]] std::unique_ptr<CSGLayer> cuts(const UInt_32 wallMaterial = 3)
        {
            std::vector<CSGLayerOperand> solids;
            solids.emplace_back(std::make_unique<Box>(), placed(-3, 0.5, 2, sizes(0.8, 1.5, 0.6)), false);
            solids.back().setMaterial(wallMaterial);
            solids.emplace_back(
                std::make_unique<CappedCone>(One<Float>(), One<Float>()), placed(3, 0.4, 0, sizes(0.3, 6, 0.3), 90),
                false
            );
            solids.emplace_back(std::make_unique<Box>(), placed(0, 0, 0, sizes(1, 0.4, 1.2)), false);
            solids.emplace_back(std::make_unique<Sphere>(), placed(0.9, 0.2, 0.3, sizes(0.5, 0.5, 0.5)), false);
            return std::make_unique<CSGLayer>(std::move(solids));
        }

        // Points within the block's box and somewhat beyond it, and directions all around
        class Rays
        {
        public:
            [[nodiscard]] Float4 origin()
            {
                return Float4(number(6), Half<Float>() + number(2), number(6), One<Float>());
            }

            [[nodiscard]] Float4 direction()
            {
                return normalize3(Float4(number(1), number(1), number(1), Zero<Float>()));
            }

        private:
            std::minstd_rand engine{17};

            [[nodiscard]] Float number(const double most)
            {
                constexpr auto Range = static_cast<double>(std::minstd_rand::max());
                return static_cast<Float>(most * (2.0 * static_cast<double>(engine()) / Range - 1.0));
            }
        };

        constexpr auto Reach = static_cast<Float>(1000);

        // The hit as the CSG node finds it, by the spans of the whole mesh
        [[nodiscard]] Float asNode(const CutMesh& form, const RayCast& cast, FacetIntersection& hitOut)
        {
            return form.CSGNode::findNearestIntersection(cast, nullptr, hitOut);
        }
    }

    TEST_CLASS(CutMeshTest)
    {
        TEST_METHOD(isTheDifferenceOfTheMeshAndTheCuts)
        {
            auto walls = 0;
            auto facets = 0;
            for (auto seed = One<UInt_32>(); seed <= static_cast<UInt_32>(6); ++seed)
            {
                const auto mesh = hills(seed);
                const CutMesh form(mesh.get(), cuts());
                Rays rays;
                for (auto ray = 0; ray < 3000; ++ray)
                {
                    const auto origin = rays.origin();
                    const auto direction = rays.direction();
                    for (const auto orientation : {-1, 0, 1})
                    {
                        const auto cast = culledRayCast(origin, direction, orientation);
                        FacetIntersection expected;
                        FacetIntersection hit;
                        const auto distance = asNode(form, cast, expected);
                        const auto found = form.findNearestIntersection(cast, nullptr, hit);
                        Assert::AreEqual(distance < cast.maxDistance, found < cast.maxDistance, L"a hit", LINE_INFO());
                        if (!(distance < cast.maxDistance))
                        {
                            continue;
                        }
                        Assert::AreEqual(distance, found, static_cast<Float>(1e-3), L"where", LINE_INFO());
                        // (at an edge either side's normal is right)
                        if (dot3(expected.msSurfaceNormal, hit.msSurfaceNormal) < static_cast<Float>(0.99))
                        {
                            const auto across = cross3(expected.msSurfaceNormal, hit.msSurfaceNormal);
                            Assert::IsTrue(length3(across) > static_cast<Float>(0.01), L"the way it faces",
                                           LINE_INFO());
                        }
                        else
                        {
                            Assert::AreEqual(expected.material, hit.material, L"its material", LINE_INFO());
                        }
                        ++(std::ranges::any_of(form.getCuts().getOperands(), [&](const CSGLayerOperand& solid)
                        {
                            return hit.node == &solid.getForm();
                        })
                               ? walls : facets);
                        FacetIntersection any;
                        Assert::IsTrue(
                            form.findAnyIntersection(cast, nullptr, any) < cast.maxDistance, L"any", LINE_INFO()
                        );
                    }
                }
            }
            Assert::IsTrue(walls > 1000 && facets > 5000, L"both are hit", LINE_INFO());
        }

        TEST_METHOD(noGroundIsInACut)
        {
            for (auto seed = One<UInt_32>(); seed <= static_cast<UInt_32>(20); ++seed)
            {
                const auto mesh = hills(seed);
                const CutMesh form(mesh.get(), cuts());
                Rays rays;
                for (auto ray = 0; ray < 500; ++ray)
                {
                    // from within the tunnel and the pit: to their walls or out of them
                    const auto side = static_cast<Float>(0.25);
                    const auto offset = rays.direction() * Float4(side);
                    const auto start = (ray % 2 == 0
                                            ? Float4(static_cast<Float>(3), static_cast<Float>(0.4), Zero<Float>(),
                                                     One<Float>())
                                            : Float4(static_cast<Float>(-3), Half<Float>(), Two<Float>(), One<Float>()))
                        + offset;
                    const auto direction = rays.direction();
                    const auto cast = culledRayCast(start, direction, 0);
                    SpanList inside;
                    form.getCuts().findSpans(cast, inside);
                    Assert::IsTrue(
                        inside.count > 0 && inside.spans[0].entry.distance <= Zero<Float>(), L"in a cut", LINE_INFO()
                    );
                    FacetIntersection hit;
                    const auto distance = form.findNearestIntersection(cast, nullptr, hit);
                    Assert::IsTrue(
                        distance > inside.spans[0].exit.distance - static_cast<Float>(1e-3), L"nothing before its wall",
                        LINE_INFO()
                    );
                    if (distance < cast.maxDistance)
                    {
                        Assert::IsTrue(
                            dot3(hit.msSurfaceNormal, direction) < static_cast<Float>(1e-3), L"seen from outside",
                            LINE_INFO()
                        );
                    }
                }
            }
        }

        TEST_METHOD(raysFromItsSurfacesLeaveThem)
        {
            const auto mesh = hills(2);
            const CutMesh form(mesh.get(), cuts());
            Rays rays;
            auto open = 0;
            for (auto ray = 0; ray < 6000; ++ray)
            {
                const auto direction = rays.direction();
                const auto cast = culledRayCast(rays.origin(), direction, -1);
                FacetIntersection hit;
                const auto distance = form.findNearestIntersection(cast, nullptr, hit);
                if (!(distance < cast.maxDistance))
                {
                    continue;
                }
                // mirrored and straight on into the ground
                const auto cosine = dot3(direction, hit.msSurfaceNormal);
                for (const auto& onward : {
                         direction - hit.msSurfaceNormal * Float4(Two<Float>() * cosine), direction
                     })
                {
                    if (std::abs(cosine) < static_cast<Float>(0.05))
                    {
                        continue;
                    }
                    const auto from = rayCastFromHit(hit, onward);
                    FacetIntersection next;
                    const auto length = form.findNearestIntersection(from, &hit, next);
                    Assert::IsTrue(
                        length > static_cast<Float>(1e-4), L"not where it starts", LINE_INFO()
                    );
                    open += length < from.maxDistance ? 0 : 1;
                }
            }
            Assert::IsTrue(open > 500, L"some see the sky", LINE_INFO());
        }

        TEST_METHOD(aCutFlushWithTheGroundIsOpen)
        {
            const auto mesh = hills(3);
            // a box whose top lies in the site's level ground, a deep one whose bottom lies in the block's
            const auto bottom = y(mesh->getBounding().minimum);
            const auto deep = Half<Float>() * (SiteHeight - bottom);
            std::vector<CSGLayerOperand> solids;
            solids.emplace_back(
                std::make_unique<Box>(), placed(-0.5, static_cast<double>(SiteHeight) - 0.2, 0, sizes(0.3, 0.2, 0.3)),
                false
            );
            solids.emplace_back(
                std::make_unique<Box>(), placed(0.7, static_cast<double>(bottom + deep), 0,
                                                sizes(0.3, static_cast<double>(deep), 0.3)), false
            );
            const CutMesh form(mesh.get(), std::make_unique<CSGLayer>(std::move(solids)));
            const auto down = [&](const double px, const double pz)
            {
                FacetIntersection hit;
                const auto cast = RayCast(
                    Ray(Float4(static_cast<Float>(px), static_cast<Float>(5), static_cast<Float>(pz), One<Float>()),
                        normalize3(Float4(static_cast<Float>(0.001), NegativeOne<Float>(), static_cast<Float>(0.002),
                                          Zero<Float>()))),
                    Zero<Float4::VectorBoolType>(), Zero<Size2>(), Reach
                );
                return form.findNearestIntersection(cast, nullptr, hit);
            };
            for (auto step = 0; step < 100; ++step)
            {
                const auto aside = -0.28 + 0.0056 * step;
                Assert::AreEqual(
                    static_cast<Float>(5) - SiteHeight + static_cast<Float>(0.4), down(-0.5 + aside, 0.3 * aside),
                    static_cast<Float>(1e-3), L"the box's floor, no lid over it", LINE_INFO()
                );
                Assert::AreEqual(Reach, down(0.7 + 0.9 * aside, 0.3 * aside), L"through all of it", LINE_INFO());
            }
            Assert::AreEqual(
                static_cast<Float>(5) - SiteHeight, down(0.1, 0.1), static_cast<Float>(1e-3), L"ground between",
                LINE_INFO()
            );
        }

        TEST_METHOD(looksOnBeyondTheCutsItsListHolds)
        {
            // a colonnade of 40 slots across the block, more than a list's spans
            const auto mesh = hills(4);
            std::vector<CSGLayerOperand> solids;
            for (auto slot = 0; slot < 40; ++slot)
            {
                solids.emplace_back(
                    std::make_unique<Box>(), placed(-4.6 + 0.2 * slot, -0.2, 0, sizes(0.03, 0.15, 6)), false
                );
            }
            const CutMesh form(mesh.get(), std::make_unique<CSGLayer>(std::move(solids)));
            const auto from = Float4(static_cast<Float>(-4.6), static_cast<Float>(-0.2), Zero<Float>(), One<Float>());
            // front faces alone: from each slot to its far wall; back faces alone: to the next slot
            for (auto slot = 0; slot < 39; ++slot)
            {
                const auto start = from
                    + Float4(static_cast<Float>(0.2 * slot), Zero<Float>(), Zero<Float>(), Zero<Float>());
                Assert::AreEqual(
                    static_cast<Float>(0.03), nearestDistance(form, culledRayCast(start, OneX<Float4>(), -1)),
                    static_cast<Float>(1e-4), L"the wall", LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<Float>(0.17), nearestDistance(form, culledRayCast(start, OneX<Float4>(), 1)),
                    static_cast<Float>(1e-4), L"the next one", LINE_INFO()
                );
            }
            // both agree with the node for rays along all of them
            Rays rays;
            for (auto ray = 0; ray < 500; ++ray)
            {
                const auto direction = normalize3(
                    OneX<Float4>() + rays.direction() * Float4(static_cast<Float>(0.02))
                );
                const auto start = from + Float4(static_cast<Float>(-1), Zero<Float>(), Zero<Float>(), Zero<Float>());
                for (const auto orientation : {-1, 0, 1})
                {
                    const auto cast = culledRayCast(start, direction, orientation);
                    FacetIntersection expected;
                    Assert::AreEqual(
                        asNode(form, cast, expected), nearestDistance(form, cast), static_cast<Float>(1e-3), L"a node",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(itsSurfacesGoOnAsTheMeshsAndTheCuts)
        {
            const auto mesh = hills(6);
            const CutMesh form(mesh.get(), cuts());
            Rays rays;
            auto walls = 0;
            auto curved = 0;
            for (auto ray = 0; ray < 3000; ++ray)
            {
                const auto cast = culledRayCast(rays.origin(), rays.direction(), -1);
                FacetIntersection hit;
                FacetIntersection onMesh;
                const auto distance = form.findNearestIntersection(cast, nullptr, hit);
                if (!(distance < cast.maxDistance))
                {
                    continue;
                }
                const auto found = form.differentialsAt(cast, hit);
                const auto alone = mesh->findNearestIntersection(cast, nullptr, onMesh);
                if (alone == distance && onMesh.node == hit.node)
                {
                    Assert::AreEqual(
                        mesh->differentialsAt(cast, onMesh).curvature, found.curvature, L"the ground's", LINE_INFO()
                    );
                    continue;
                }
                if (hit.node == &form.getCuts().getOperands()[3].getForm())
                {
                    // the ball of radius 0.5, seen from inside
                    ++curved;
                    Assert::AreEqual(-Two<Float>(), found.curvature, static_cast<Float>(0.01), L"hollow", LINE_INFO());
                }
                ++walls;
            }
            Assert::IsTrue(walls > 100 && curved > 5, L"walls too", LINE_INFO());
        }

        TEST_METHOD(findsTheFloorAlsoAboveAnEdgeOfTheMesh)
        {
            // rays into the pit towards points of a diagonal of the mesh's bottom, an edge of its facets there: some
            // slip through between the two
            const auto mesh = hills(5);
            std::vector<CSGLayerOperand> pit;
            pit.emplace_back(std::make_unique<Box>(), placed(-2.5, 1.5, 2.5, sizes(0.5, 1.5, 0.5)), false);
            const CutMesh form(mesh.get(), std::make_unique<CSGLayer>(std::move(pit)));
            const auto bottom = y(mesh->getBounding().minimum);
            std::mt19937 generator(3);
            const auto random = [&generator](const double from, const double to)
            {
                return from + (to - from) * (static_cast<double>(generator() >> 1u) / static_cast<double>(1u << 31u));
            };
            for (auto ray = 0; ray < 4000; ++ray)
            {
                const auto along = random(2.4, 2.6);
                const auto target = Float4(
                    static_cast<Float>(-along), bottom, static_cast<Float>(along), One<Float>()
                );
                const auto origin = Float4(
                    static_cast<Float>(random(-2.7, -2.3)), static_cast<Float>(4), static_cast<Float>(random(2.3, 2.7)),
                    One<Float>()
                );
                const auto cast = culledRayCast(origin, normalize3(target - origin), -1);
                FacetIntersection hit;
                const auto distance = form.findNearestIntersection(cast, nullptr, hit);
                Assert::AreEqual(
                    Zero<Float>(), y(point(cast.ray, distance)), static_cast<Float>(1e-4), L"the pit's floor",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(keepsTheMeshsHitsBesideTheCuts)
        {
            const auto mesh = hills(5);
            const CutMesh form(mesh.get(), cuts());
            Assert::IsTrue(form.isSolid() && !form.isInfinite(), L"a solid", LINE_INFO());
            Assert::IsTrue(
                allTrue(form.getBounding().minimum == mesh->getBounding().minimum)
                    && allTrue(form.getBounding().maximum == mesh->getBounding().maximum), L"as large", LINE_INFO()
            );
            Assert::IsTrue(
                form.getIndividualIntersectionCosts() > mesh->getIndividualIntersectionCosts()
                    && form.getIndividualIntersectionCosts() < form.CSGNode::getIndividualIntersectionCosts(),
                L"dearer than the mesh, cheaper than its spans", LINE_INFO()
            );
            const auto cast = culledRayCast(
                Float4(static_cast<Float>(-3), static_cast<Float>(6), static_cast<Float>(-3), One<Float>()),
                -OneY<Float4>(), -1
            );
            FacetIntersection expected;
            FacetIntersection hit;
            Assert::AreEqual(
                mesh->findNearestIntersection(cast, nullptr, expected),
                form.findNearestIntersection(cast, nullptr, hit),
                L"the same hit", LINE_INFO()
            );
            Assert::IsTrue(hit.node == expected.node && allTrue(hit.smoothedNormal == expected.smoothedNormal),
                           L"on the mesh, smoothed", LINE_INFO());
        }
    };
}
