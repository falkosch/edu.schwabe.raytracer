#include "raytracing_tests.h"

#include "../form_ray_checks.h"
#include "../meshes/cut_cube.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/csg/merge_spans.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/forms/meshes/MeshGeometryNode.h>
#include <raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>

#include <algorithm>
#include <cmath>
#include <memory>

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

        CSGOperand operand(std::unique_ptr<const Form> form, const TransformInfo& transform = TransformInfo())
        {
            return CSGOperand(std::move(form), transform);
        }

        std::unique_ptr<CSGNode> node(const CSGOperation operation, CSGOperand first, CSGOperand second)
        {
            return std::make_unique<CSGNode>(operation, std::move(first), std::move(second));
        }

        Float3 at(const double x, const double y, const double z)
        {
            return Float3(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z));
        }

        Float4 point4(const double x, const double y, const double z)
        {
            return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>());
        }

        // Signed distances in double precision (iq's), combined by min and max: bounds that the reference may step by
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

        // around y, from -height to height
        double cylinder(const double x, const double y, const double z, const double radius, const double height)
        {
            const auto dx = std::sqrt(x * x + z * z) - radius;
            const auto dy = std::abs(y) - height;
            const auto ox = std::max(dx, 0.0);
            const auto oy = std::max(dy, 0.0);
            return std::min(std::max(dx, dy), 0.0) + std::sqrt(ox * ox + oy * oy);
        }

        double torus(const double x, const double y, const double z, const double major, const double tube)
        {
            const auto across = std::sqrt(x * x + z * z) - major;
            return std::sqrt(across * across + y * y) - tube;
        }

        // A lens: two unit spheres 0.6 above and below the origin, intersected
        std::unique_ptr<CSGNode> lens()
        {
            return node(
                CSGOperation::Intersection, operand(std::make_unique<Sphere>(), placement(at(0, -0.6, 0))),
                operand(std::make_unique<Sphere>(), placement(at(0, 0.6, 0)))
            );
        }

        // A death star: the unit sphere without a sphere of radius 0.6 at (0.7, 0.3, 0.4), scaled from the unit one
        std::unique_ptr<CSGNode> deathStar()
        {
            return node(
                CSGOperation::Difference, operand(std::make_unique<Sphere>()),
                operand(std::make_unique<Sphere>(), placement(at(0.7, 0.3, 0.4), Float3(static_cast<Float>(0.6))))
            );
        }

        double deathStarDistance(const double x, const double y, const double z)
        {
            return std::max(sphere(x, y, z, 1.0), -sphere(x - 0.7, y - 0.3, z - 0.4, 0.6));
        }
    }

    TEST_CLASS(CSGNodeTest)
    {
    public:
        TEST_METHOD(aLensIsWhereBothSpheresAre)
        {
            const auto form = lens();
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                return std::max(sphere(x, y + 0.6, z, 1.0), sphere(x, y - 0.6, z, 1.0));
            });
            // from above: the upper face is the lower sphere's
            const auto hit = nearestHit(*form, rayCast(point4(0, 3, 0), -OneY<Float4>()));
            Assert::AreEqual(static_cast<Float>(0.4), y(hit.msVertex), static_cast<Float>(1e-5), L"top", LINE_INFO());
            assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
            Assert::IsTrue(hit.node == &form->getFirst().getForm(), L"the lower sphere's surface", LINE_INFO());
        }

        TEST_METHOD(aLensSeenFromInsideShowsItsBackFaces)
        {
            const auto form = lens();
            // a refracted ray inside the glass sees the exit only
            Assert::AreEqual(
                static_cast<Float>(0.4), nearestDistance(*form, culledRayCast(OneW<Float4>(), OneY<Float4>(), 1)),
                static_cast<Float>(1e-5), L"exit", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(100), nearestDistance(*form, culledRayCast(OneW<Float4>(), OneY<Float4>(), -1)),
                L"no front face ahead", LINE_INFO()
            );
        }

        TEST_METHOD(aDeathStarIsTheSphereWithoutTheOther)
        {
            const auto form = deathStar();
            assertMatchesSignedDistance(*form, deathStarDistance);
        }

        TEST_METHOD(theSubtractedSurfaceFacesOutOfTheDifference)
        {
            // a unit sphere without one of radius 0.5 around (0, 0, 1): a crater on +z
            const auto form = node(
                CSGOperation::Difference, operand(std::make_unique<Sphere>()),
                operand(
                    std::make_unique<Sphere>(
                        Float4(Zero<Float>(), Zero<Float>(), One<Float>(), One<Float>()), Half<Float>()
                    )
                )
            );
            const auto hit = nearestHit(*form, rayCast(point4(0, 0, 3), -OneZ<Float4>()));
            Assert::AreEqual(
                Half<Float>(), z(hit.msVertex), static_cast<Float>(1e-5), L"the crater's floor", LINE_INFO()
            );
            assertDirection(OneZ<Float4>(), hit.surfaceNormal, L"out of the crater's floor");
            assertDirection(OneZ<Float4>(), hit.msSurfaceNormal, L"in model space");
            assertDirection(OneZ<Float4>(), hit.smoothedNormal, L"smoothed");
            Assert::IsTrue(hit.node == &form->getSecond().getForm(), L"the subtracted sphere's surface", LINE_INFO());
        }

        TEST_METHOD(aHollowSphereIsSeenThroughFromItsInnerSurface)
        {
            // a shell between the radii 0.5 and 1, as glass: a ray inside the shell, out of it into the cavity, on
            // through the cavity to its far wall
            const auto form = node(
                CSGOperation::Difference, operand(std::make_unique<Sphere>()),
                operand(std::make_unique<Sphere>(), placement(Zero<Float3>(), Float3(Half<Float>())))
            );
            const auto origin = point4(0, 0, -2);
            const auto entry = nearestHit(*form, rayCast(origin, OneZ<Float4>()));
            Assert::AreEqual(NegativeOne<Float>(), z(entry.msVertex), static_cast<Float>(1e-5), L"entry", LINE_INFO());
            const auto inside = rayCastFromHit(entry, OneZ<Float4>(), 1);
            FacetIntersection exit{};
            Assert::AreEqual(
                Half<Float>(), form->findNearestIntersection(inside, nullptr, exit), static_cast<Float>(1e-5),
                L"into the cavity", LINE_INFO()
            );
            assertDirection(OneZ<Float4>(), exit.surfaceNormal, L"the cavity's wall faces into it");
            const auto through = rayCastFromHit(exit, OneZ<Float4>(), -1);
            FacetIntersection wall{};
            Assert::AreEqual(
                One<Float>(), form->findNearestIntersection(through, nullptr, wall), static_cast<Float>(1e-5),
                L"the far wall", LINE_INFO()
            );
            assertDirection(-OneZ<Float4>(), wall.surfaceNormal, L"facing back into the cavity");
            Assert::IsTrue(wall.node == &form->getSecond().getForm(), L"the inner sphere's surface", LINE_INFO());
        }

        TEST_METHOD(aBoxWithoutACylinder)
        {
            // a scaled operand: the cylinder of radius 0.5 through the box along y
            const auto form = node(
                CSGOperation::Difference, operand(std::make_unique<Box>()),
                operand(
                    std::make_unique<CappedCone>(One<Float>(), One<Float>()),
                    placement(Zero<Float3>(), at(0.5, 1.5, 0.5))
                )
            );
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                return std::max(box(x, y, z, 1.0, 1.0, 1.0), -cylinder(x, y, z, 0.5, 1.5));
            });
            // down the hole
            Assert::AreEqual(
                static_cast<Float>(100), nearestDistance(*form, rayCast(point4(0, 3, 0), -OneY<Float4>())), L"hole",
                LINE_INFO()
            );
        }

        TEST_METHOD(aBoxWithoutACubeMesh)
        {
            // a closed mesh as an operand: the cube of half size 0.5 scaled to 0.6, cut out of a corner
            const auto form = node(
                CSGOperation::Difference, operand(std::make_unique<Box>()),
                operand(
                    Mesh::buildCubeMesh(
                        std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                        std::make_unique<BruteForceSAHKDTreeBalancer>()
                    ),
                    placement(at(0.6, 0.6, 0), Float3(static_cast<Float>(1.2)))
                )
            );
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                return std::max(box(x, y, z, 1.0, 1.0, 1.0), -box(x - 0.6, y - 0.6, z, 0.6, 0.6, 0.6));
            });
            // its hits name the mesh's facets
            const auto hit = nearestHit(*form, rayCast(point4(0.6, 3, 0), -OneY<Float4>()));
            Assert::AreEqual(Zero<Float>(), y(hit.msVertex), static_cast<Float>(1e-5), L"the cut's floor",
                             LINE_INFO());
            Assert::IsTrue(y(hit.msSurfaceNormal) > static_cast<Float>(0.99), L"facing up", LINE_INFO());
            Assert::IsNotNull(dynamic_cast<const MeshGeometryNode*>(hit.node), L"a facet of the cube", LINE_INFO());

            // a mesh the resources hold, borrowed by both operands: the hits are on the node, which a ray from there
            // tells them
            const auto cube = Mesh::buildCubeMesh(
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<BruteForceSAHKDTreeBalancer>()
            );
            const auto twice = node(
                CSGOperation::Union, CSGOperand(cube.get(), placement(at(-1, 0, 0))),
                CSGOperand(cube.get(), placement(at(1, 0, 0)))
            );
            const auto first = nearestHit(*twice, rayCast(point4(-3, 0.1, 0.05), OneX<Float4>()));
            Assert::IsTrue(first.node == twice.get(), L"on the node", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(-1.5), x(first.msVertex), static_cast<Float>(1e-5), L"the first cube",
                             LINE_INFO());
            // on through the first cube (culling its front faces, as inside glass) to its far side
            Assert::AreEqual(One<Float>(), nearestDistance(*twice, rayCastFromHit(first, OneX<Float4>(), 1)),
                             static_cast<Float>(1e-5), L"its far side", LINE_INFO());
            // culling its back faces: on to the second cube's near side, the facet the ray starts on in the first
            Assert::AreEqual(Two<Float>(), nearestDistance(*twice, rayCastFromHit(first, OneX<Float4>(), -1)),
                             static_cast<Float>(1e-5), L"the second cube's near side", LINE_INFO());
        }

        // A cut-out part of an operand's surface isn't seen: the ray goes on to what lies behind it
        TEST_METHOD(aMeshOperandsCutoutsShowWhatLiesBehind)
        {
            const auto down = [](const double px, const Int orientation = 0)
            {
                return culledRayCast(point4(px, 0.1, 5), -OneZ<Float4>(), orientation);
            };
            const auto distanceOf = [](const Form& form, const RayCast& cast)
            {
                const auto distance = nearestDistance(form, cast);
                return distance < cast.maxDistance ? static_cast<double>(distance) : -1.0;
            };
            const auto assertDistance = [&](const double expected, const Form& form, const RayCast& cast,
                                            const wchar_t* const what)
            {
                Assert::AreEqual(expected, distanceOf(form, cast), 1e-4, what, LINE_INFO());
            };
            for (const auto withTree : {false, true})
            {
                const auto cube = cutCube(withTree);
                const auto elsewhere = [] { return operand(std::make_unique<Sphere>(), placement(at(20, 0, 0))); };

                // alone, it is seen as the mesh by itself is, whichever faces are culled
                const auto alone =
                    node(CSGOperation::Union, CSGOperand(cube.get(), placement(at(0, 0, 0))), elsewhere());
                auto hits = 0;
                for (auto i = 0; i < 400; ++i)
                {
                    const auto origin = point4(-1.9 + 0.0951 * (i % 40), -0.8 + 0.161 * (i / 40), 3);
                    const auto target = point4(0.45 * std::cos(2.4 * i), 0.45 * std::sin(2.4 * i), 0.2);
                    for (const auto orientation : {-1, 0, 1})
                    {
                        const auto cast = culledRayCast(origin, normalize3(target - origin), orientation);
                        const auto expected = distanceOf(*cube, cast);
                        hits += expected > 0.0 ? 1 : 0;
                        assertDistance(expected, *alone, cast, L"as the mesh by itself");
                    }
                }
                Assert::IsTrue(hits > 400, L"the rays hit it", LINE_INFO());

                assertDistance(4.5, *alone, down(0.25), L"the front face where it is there");
                assertDistance(-1, *alone, down(-0.25), L"through both faces where they are cut out");
                Assert::IsTrue(nearestHit(*alone, down(0.25)).node == alone.get(), L"on the node", LINE_INFO());

                // a box of the same faces fills the holes, whichever comes first
                const auto filled = [&](const bool cubeFirst)
                {
                    auto mesh = CSGOperand(cube.get(), placement(at(0, 0, 0)));
                    auto box = operand(std::make_unique<Box>(), placement(at(0, 0, 0), Float3(Half<Float>())));
                    return cubeFirst ? node(CSGOperation::Union, std::move(mesh), std::move(box))
                                     : node(CSGOperation::Union, std::move(box), std::move(mesh));
                };
                assertDistance(4.5, *filled(true), down(-0.25), L"the box's face");
                assertDistance(4.5, *filled(false), down(-0.25), L"the box's face");

                // cut out of a box, its own cutouts are holes in the cut's floor: on to the box's far side
                const auto cut = node(
                    CSGOperation::Difference, operand(std::make_unique<Box>()),
                    CSGOperand(cube.get(), placement(at(0, 0, 0.8)))
                );
                assertDistance(4.7, *cut, down(0.25), L"the cut's floor at z = 0.3");
                assertDistance(6, *cut, down(-0.25), L"through its hole: the box's far side");
                assertDistance(-1, *cut, down(-0.25, -1), L"which is culled as a back face");
                const auto beside = nearestHit(*cut, down(0.25));
                Assert::IsTrue(z(beside.msSurfaceNormal) > static_cast<Float>(0.99), L"facing up", LINE_INFO());

                // the solid is what it was
                SpanList spans;
                alone->findSpans(down(-0.25), spans);
                Assert::AreEqual(One<ASizeT>(), spans.count, L"inside the cube", LINE_INFO());
                Assert::IsTrue(spans.spans[0].entry.cutOut && spans.spans[0].exit.cutOut, L"both cut out", LINE_INFO());
            }
        }

        TEST_METHOD(aSphereCutByAPlane)
        {
            // the half-space below z = 0.3, turned by 90 degrees about x: below y = 0.3
            const auto form = node(
                CSGOperation::Intersection, operand(std::make_unique<Sphere>()),
                operand(std::make_unique<Plane>(), placement(at(0, 0.3, 0), One<Float3>(), at(-90, 0, 0)))
            );
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                return std::max(sphere(x, y, z, 1.0), y - 0.3);
            });
            Assert::IsFalse(form->isInfinite(), L"finite", LINE_INFO());
        }

        TEST_METHOD(aBoxWithoutATorus)
        {
            // an operand a ray crosses twice
            const auto form = node(
                CSGOperation::Difference,
                operand(std::make_unique<Box>(point4(-0.9, -0.15, -0.9), point4(0.9, 0.15, 0.9))),
                operand(std::make_unique<Torus>(static_cast<Float>(0.25)))
            );
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                return std::max(box(x, y, z, 0.9, 0.15, 0.9), -torus(x, y, z, 0.75, 0.25));
            });
        }

        TEST_METHOD(namesTheMaterialOfTheOperandItsHitLiesOn)
        {
            // a unit sphere without one of radius 0.5 around (0, 0, 1), its crater in material 2, in a union with a
            // sphere at x = 3: the difference in material 1, where its crater's doesn't count
            auto crater = operand(std::make_unique<Sphere>(point4(0, 0, 1), Half<Float>()));
            crater.setMaterial(Two<UInt_32>());
            auto difference =
                operand(node(CSGOperation::Difference, operand(std::make_unique<Sphere>()), std::move(crater)));
            difference.setMaterial(One<UInt_32>());
            const auto form = node(
                CSGOperation::Union, std::move(difference), operand(std::make_unique<Sphere>(), placement(at(3, 0, 0)))
            );
            const auto materialAt = [&](const Float4& origin, const Float4& direction)
            {
                // a record that held another hit's material
                auto hit = FacetIntersection();
                hit.material = static_cast<UInt_32>(7);
                const auto distance = form->findNearestIntersection(rayCast(origin, direction), nullptr, hit);
                Assert::IsTrue(distance < static_cast<Float>(100), L"a hit", LINE_INFO());
                return hit.material;
            };
            Assert::AreEqual(Two<UInt_32>(), materialAt(point4(0, 0, 3), -OneZ<Float4>()), L"the crater's",
                             LINE_INFO());
            Assert::AreEqual(One<UInt_32>(), materialAt(point4(0, 0, -3), OneZ<Float4>()), L"the difference's",
                             LINE_INFO());
            Assert::AreEqual(Zero<UInt_32>(), materialAt(point4(3, 0, 3), -OneZ<Float4>()), L"none: the object's",
                             LINE_INFO());
        }

        TEST_METHOD(theSpansOfAMaterialsPart)
        {
            // unit spheres at x = -0.5 and 0.5, the second in material 1; a ray along x from -5
            const auto spans = [](const CSGOperation operation, const UInt_32 material)
            {
                auto second = operand(std::make_unique<Sphere>(), placement(at(0.5, 0, 0)));
                second.setMaterial(One<UInt_32>());
                const auto form =
                    node(operation, operand(std::make_unique<Sphere>(), placement(at(-0.5, 0, 0))), std::move(second));
                SpanList list;
                form->findMaterialSpans(rayCast(point4(-5, 0, 0), OneX<Float4>()), material, Zero<UInt_32>(), list);
                return list;
            };
            const auto isSpan = [](const SpanList& list, const double entry, const double exit)
            {
                Assert::AreEqual(ASizeT{1}, list.count, L"one span", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(entry), list.spans[0].entry.distance, static_cast<Float>(1e-4),
                                 L"entry", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(exit), list.spans[0].exit.distance, static_cast<Float>(1e-4),
                                 L"exit", LINE_INFO());
            };
            // the union's parts are its operands
            isSpan(spans(CSGOperation::Union, Zero<UInt_32>()), 3.5, 5.5);
            isSpan(spans(CSGOperation::Union, One<UInt_32>()), 4.5, 6.5);
            // a subtracted operand is no part, and takes away from the other's
            isSpan(spans(CSGOperation::Difference, Zero<UInt_32>()), 3.5, 4.5);
            Assert::IsTrue(spans(CSGOperation::Difference, One<UInt_32>()).empty(), L"no part", LINE_INFO());
            // an intersection is of both
            isSpan(spans(CSGOperation::Intersection, Zero<UInt_32>()), 4.5, 5.5);
            isSpan(spans(CSGOperation::Intersection, One<UInt_32>()), 4.5, 5.5);
            Assert::IsTrue(spans(CSGOperation::Union, Two<UInt_32>()).empty(), L"no operand's", LINE_INFO());
        }

        TEST_METHOD(nestedNodes)
        {
            // the CSG logo: the box and the sphere intersected, without the union of three cylinders along the axes
            auto cylinders = node(
                CSGOperation::Union,
                operand(node(
                    CSGOperation::Union,
                    operand(
                        std::make_unique<CappedCone>(One<Float>(), One<Float>()),
                        placement(Zero<Float3>(), at(0.5, 2, 0.5))
                    ),
                    operand(
                        std::make_unique<CappedCone>(One<Float>(), One<Float>()),
                        placement(Zero<Float3>(), at(0.5, 2, 0.5), at(90, 0, 0))
                    )
                )),
                operand(
                    std::make_unique<CappedCone>(One<Float>(), One<Float>()),
                    placement(Zero<Float3>(), at(0.5, 2, 0.5), at(0, 0, 90))
                )
            );
            const auto form = node(
                CSGOperation::Difference,
                operand(node(
                    CSGOperation::Intersection, operand(std::make_unique<Box>()),
                    operand(std::make_unique<Sphere>(), placement(Zero<Float3>(), Float3(static_cast<Float>(1.3))))
                )),
                operand(std::move(cylinders))
            );
            Assert::AreEqual(static_cast<ASizeT>(3), form->getDepth(), L"depth", LINE_INFO());
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                const auto rounded = std::max(box(x, y, z, 1.0, 1.0, 1.0), sphere(x, y, z, 1.3));
                const auto crossing = std::min(
                    cylinder(x, y, z, 0.5, 2.0), std::min(cylinder(x, z, y, 0.5, 2.0), cylinder(y, x, z, 0.5, 2.0))
                );
                return std::max(rounded, -crossing);
            });
        }

        TEST_METHOD(aPlacedNodeAsAnOperand)
        {
            // the death star moved, scaled and turned inside another node
            const auto form = node(
                CSGOperation::Union,
                operand(deathStar(), placement(at(0.2, 0, 0), Float3(Half<Float>()), at(0, 30, 0))),
                operand(std::make_unique<Box>(), placement(at(-0.5, 0, 0), Float3(static_cast<Float>(0.25))))
            );
            assertMatchesSignedDistance(*form, [](const double x, const double y, const double z)
            {
                // back into the death star's space: moved, turned by -30 degrees about y, scaled by 2
                const auto px = x - 0.2;
                const auto angle = -30.0 * 3.14159265358979323846 / 180.0;
                const auto rx = std::cos(angle) * px + std::sin(angle) * z;
                const auto rz = -std::sin(angle) * px + std::cos(angle) * z;
                const auto star = 0.5 * deathStarDistance(2.0 * rx, 2.0 * y, 2.0 * rz);
                return std::min(star, box(x + 0.5, y, z, 0.25, 0.25, 0.25));
            });
        }

        TEST_METHOD(boundsPerOperation)
        {
            const auto unit = [] { return operand(std::make_unique<Sphere>()); };
            const auto moved = [] { return operand(std::make_unique<Sphere>(), placement(at(1, 0, 0))); };
            const auto unionBounds = node(CSGOperation::Union, unit(), moved())->getBounding();
            Assert::AreEqual(NegativeOne<Float>(), x(unionBounds.minimum), L"union min", LINE_INFO());
            Assert::AreEqual(Two<Float>(), x(unionBounds.maximum), L"union max", LINE_INFO());
            const auto intersectionBounds = node(CSGOperation::Intersection, unit(), moved())->getBounding();
            Assert::AreEqual(Zero<Float>(), x(intersectionBounds.minimum), L"intersection min", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(intersectionBounds.maximum), L"intersection max", LINE_INFO());
            const auto differenceBounds = node(CSGOperation::Difference, unit(), moved())->getBounding();
            Assert::AreEqual(NegativeOne<Float>(), x(differenceBounds.minimum), L"difference min", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(differenceBounds.maximum), L"difference max", LINE_INFO());
        }

        TEST_METHOD(infiniteWhereAHalfSpaceRemains)
        {
            const auto sphere = [] { return operand(std::make_unique<Sphere>()); };
            const auto plane = [] { return operand(std::make_unique<Plane>()); };
            Assert::IsTrue(node(CSGOperation::Union, sphere(), plane())->isInfinite(), L"union", LINE_INFO());
            Assert::IsFalse(
                node(CSGOperation::Intersection, sphere(), plane())->isInfinite(), L"intersection", LINE_INFO()
            );
            Assert::IsFalse(
                node(CSGOperation::Difference, sphere(), plane())->isInfinite(), L"sphere without", LINE_INFO()
            );
            Assert::IsTrue(
                node(CSGOperation::Difference, plane(), sphere())->isInfinite(), L"plane without", LINE_INFO()
            );
            // a pit in the floor: from above into it, and along the floor's inside never out
            const auto pit = node(CSGOperation::Difference, plane(), sphere());
            Assert::AreEqual(
                static_cast<Float>(4), nearestDistance(*pit, rayCast(point4(0, 0, 3), -OneZ<Float4>())),
                static_cast<Float>(1e-5), L"the pit's bottom", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(100), nearestDistance(*pit, culledRayCast(point4(3, 0, -2), OneX<Float4>(), 1)),
                L"the half-space has no exit", LINE_INFO()
            );
        }

        TEST_METHOD(countsTheOperandsFaces)
        {
            const auto form = node(
                CSGOperation::Difference, operand(std::make_unique<CappedCone>()), operand(std::make_unique<Sphere>())
            );
            Assert::AreEqual(static_cast<ASizeT>(3), form->getFaceCount(), L"faces", LINE_INFO());
            Assert::AreEqual(One<ASizeT>(), form->getDepth(), L"depth", LINE_INFO());
            Assert::IsTrue(form->isSolid(), L"a solid", LINE_INFO());
            Assert::IsTrue(
                form->getIndividualIntersectionCosts()
                    > CappedCone().getIndividualIntersectionCosts() + Sphere().getIndividualIntersectionCosts(),
                L"costs", LINE_INFO()
            );
        }

        TEST_METHOD(weighsItsOperandsCostsByTheRaysThatReachThem)
        {
            // two unit spheres 20 apart: the rays through the union's box (22 x 2 x 2, area 184) reach either sphere's
            // box (area 24) in 24 of 184
            TransformInfo left, right;
            left.translation = Float3(static_cast<Float>(-10), Zero<Float>(), Zero<Float>());
            right.translation = Float3(static_cast<Float>(10), Zero<Float>(), Zero<Float>());
            const auto apart = node(CSGOperation::Union, CSGOperand(std::make_unique<Sphere>(), left),
                                    CSGOperand(std::make_unique<Sphere>(), right));
            const auto sphere = Sphere().getIndividualIntersectionCosts();
            const auto reached = CSGNode::OperandCosts + sphere;
            Assert::AreEqual(CSGNode::MergeCosts + Two<Float>() * static_cast<Float>(24.0 / 184.0) * reached,
                             apart->getIndividualIntersectionCosts(), static_cast<Float>(1e-3), L"apart", LINE_INFO());

            // a sphere cut by a half-space: all rays reach both (the plane has no bounds)
            const auto cut = node(CSGOperation::Intersection, operand(std::make_unique<Sphere>()),
                                  operand(std::make_unique<Plane>()));
            Assert::AreEqual(CSGNode::MergeCosts + reached + CSGNode::OperandCosts
                                 + Plane().getIndividualIntersectionCosts(),
                             cut->getIndividualIntersectionCosts(), static_cast<Float>(1e-3), L"cut", LINE_INFO());

            // a difference's bounds are the first operand's: of a subtracted sphere beyond them, the part within
            TransformInfo beyond;
            beyond.translation = Float3(static_cast<Float>(1.5), Zero<Float>(), Zero<Float>());
            const auto bitten = node(CSGOperation::Difference, operand(std::make_unique<Sphere>()),
                                     CSGOperand(std::make_unique<Sphere>(), beyond));
            // the overlap 0.5 x 2 x 2 (area 12) of the box 2 x 2 x 2 (area 24)
            Assert::AreEqual(CSGNode::MergeCosts + reached + Half<Float>() * reached,
                             bitten->getIndividualIntersectionCosts(), static_cast<Float>(1e-3), L"bitten",
                             LINE_INFO());
        }

        TEST_METHOD(countsAMeshOperandsSpansNotItsNearestTest)
        {
            // a mesh's spans go on through all of it: more cycles than its nearest test, which other forms' don't take
            const auto mesh = Mesh::buildCubeMesh(
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<BruteForceSAHKDTreeBalancer>()
            );
            const auto nearest = mesh->getIndividualIntersectionCosts();
            Assert::AreEqual(Mesh::SpanCostsRatio * nearest, mesh->getSpanCosts(), static_cast<Float>(1e-4), L"mesh",
                             LINE_INFO());
            Assert::AreEqual(Sphere().getIndividualIntersectionCosts(), Sphere().getSpanCosts(), L"sphere",
                             LINE_INFO());

            // a plane cuts it: all rays reach both
            const auto cut = node(
                CSGOperation::Intersection,
                operand(Mesh::buildCubeMesh(
                    std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                    std::make_unique<BruteForceSAHKDTreeBalancer>()
                )),
                operand(std::make_unique<Plane>())
            );
            Assert::AreEqual(
                CSGNode::MergeCosts + Two<Float>() * CSGNode::OperandCosts + Mesh::SpanCostsRatio * nearest
                    + Plane().getIndividualIntersectionCosts(),
                cut->getIndividualIntersectionCosts(), static_cast<Float>(1e-3), L"cut", LINE_INFO()
            );
        }

        TEST_METHOD(looksOnBeyondTheSpansItsListsHold)
        {
            // 32 small spheres along x in a tree of unions, whose lists hold 16 spans, cut to those from x = 19.5 on
            std::vector<std::unique_ptr<const Form>> level;
            for (auto index = 0; index < 32; ++index)
            {
                level.push_back(std::make_unique<Sphere>(point4(index, 0, 0), static_cast<Float>(0.4)));
            }
            while (level.size() > 1)
            {
                std::vector<std::unique_ptr<const Form>> next;
                for (ASizeT index = 0; index < level.size(); index += 2)
                {
                    next.push_back(node(
                        CSGOperation::Union, operand(std::move(level[index])), operand(std::move(level[index + 1]))
                    ));
                }
                level = std::move(next);
            }
            const auto form = node(
                CSGOperation::Intersection, operand(std::move(level.front())),
                operand(std::make_unique<Box>(point4(19.5, -1, -1), point4(40, 1, 1)))
            );
            const auto cast = RayCast(
                Ray(point4(-1, 0, 0), OneX<Float4>()), Zero<Float4::VectorBoolType>(), Size2(0, 0),
                static_cast<Float>(1000)
            );
            Assert::AreEqual(
                static_cast<Float>(20.6), nearestDistance(*form, cast), static_cast<Float>(1e-4), L"the 21st sphere",
                LINE_INFO()
            );
            const auto backwards = RayCast(
                Ray(point4(40, 0, 0), -OneX<Float4>()), Zero<Float4::VectorBoolType>(), Size2(0, 0),
                static_cast<Float>(1000)
            );
            Assert::AreEqual(
                static_cast<Float>(8.6), nearestDistance(*form, backwards), static_cast<Float>(1e-4),
                L"the last sphere", LINE_INFO()
            );
        }

        TEST_METHOD(looksOnBeyondAnOperandWithoutSpansAsFarAsItKnows)
        {
            // the spheres cut to those from x = 19.5 on are the first operand of further nodes: its list is empty where
            // its operands' lists were full before the first sphere that counts, which isn't the end of the ray
            const auto cutSpheres = []
            {
                std::vector<std::unique_ptr<const Form>> level;
                for (auto index = 0; index < 32; ++index)
                {
                    level.push_back(std::make_unique<Sphere>(point4(index, 0, 0), static_cast<Float>(0.4)));
                }
                while (level.size() > 1)
                {
                    std::vector<std::unique_ptr<const Form>> next;
                    for (ASizeT index = 0; index < level.size(); index += 2)
                    {
                        next.push_back(node(
                            CSGOperation::Union, operand(std::move(level[index])), operand(std::move(level[index + 1]))
                        ));
                    }
                    level = std::move(next);
                }
                return node(
                    CSGOperation::Intersection, operand(std::move(level.front())),
                    operand(std::make_unique<Box>(point4(19.5, -1, -1), point4(40, 1, 1)))
                );
            };
            const auto cast = RayCast(
                Ray(point4(-1, 0, 0), OneX<Float4>()), Zero<Float4::VectorBoolType>(), Size2(0, 0),
                static_cast<Float>(1000)
            );
            const auto beside = [] { return operand(std::make_unique<Sphere>(point4(25.5, 0.9, 0), Half<Float>())); };
            for (const auto operation : {CSGOperation::Difference, CSGOperation::Intersection, CSGOperation::Union})
            {
                auto second = operation == CSGOperation::Intersection
                    ? operand(std::make_unique<Box>(point4(-10, -2, -2), point4(50, 2, 2)))
                    : beside();
                const auto form = node(operation, operand(cutSpheres()), std::move(second));
                Assert::AreEqual(
                    static_cast<Float>(20.6), nearestDistance(*form, cast), static_cast<Float>(1e-4),
                    L"the 21st sphere", LINE_INFO()
                );
            }
        }

        TEST_METHOD(looksOnFromJustBeforeTheCrossingItsListsEndAt)
        {
            // rays into a row of thin plates, more than the lists hold: the crossing at which a list ends is found
            // again from just before it, whatever the rounding
            constexpr auto Plates = 40;
            std::vector<std::unique_ptr<const Form>> level;
            for (auto index = 0; index < Plates; ++index)
            {
                level.push_back(std::make_unique<Box>(point4(index, -5, -5), point4(index + 0.01, 5, 5)));
            }
            while (level.size() > 1)
            {
                std::vector<std::unique_ptr<const Form>> next;
                for (ASizeT index = 0; index + 1 < level.size(); index += 2)
                {
                    next.push_back(node(
                        CSGOperation::Union, operand(std::move(level[index])), operand(std::move(level[index + 1]))
                    ));
                }
                if (level.size() % 2 == 1)
                {
                    next.push_back(std::move(level.back()));
                }
                level = std::move(next);
            }
            for (auto step = 0; step < 50; ++step)
            {
                const auto slope = 0.002 * step;
                const auto away = 0.37 * step;
                const auto direction = normalize3(Float4(
                    One<Float>(), static_cast<Float>(slope), static_cast<Float>(0.5 * slope), Zero<Float>()
                ));
                const auto origin = point4(-1.0 - away, -0.02 * step, 0.01 * step);
                const auto cast = RayCast(
                    Ray(origin, direction), Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(1000)
                );
                SpanList spans;
                level.front()->findSpans(cast, spans);
                Assert::IsTrue(spans.knownUntil < Infinity<Float>(), L"more than a list holds", LINE_INFO());
                // on from where the list ends: its last crossing is seen again
                const auto from = beforeCrossing(spans.knownUntil);
                Assert::IsTrue(from < spans.knownUntil && from > Zero<Float>(), L"before it", LINE_INFO());
                SpanList onwards;
                level.front()->findSpans(
                    RayCast(
                        Ray(point(cast.ray, from), direction), Zero<Float4::VectorBoolType>(), Size2(0, 0),
                        static_cast<Float>(1000)
                    ),
                    onwards
                );
                Assert::IsTrue(onwards.count > Zero<ASizeT>(), L"plates behind it", LINE_INFO());
                const auto& [entry, exit] = onwards.spans[0];
                const auto next = entry.distance > Zero<Float>() ? entry.distance : exit.distance;
                Assert::AreEqual(
                    spans.knownUntil - from, next, static_cast<Float>(1e-4), L"the crossing it ended at", LINE_INFO()
                );
            }
        }
    };
}
