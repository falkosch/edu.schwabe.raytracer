#include "raytracing_tests.h"

#include "../common/TempFile.h"

#include <raytracing/geometry/SurfaceDifferentials.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Lathe.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Wedge.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/scene/SceneObject.h>

#include <cmath>
#include <fstream>
#include <functional>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace raytracer::test
{
    // How the forms' texture coordinates and normals vary around a hit, against the hits of rays beside it
    TEST_CLASS(SurfaceDifferentialsTest)
    {
        // A surface to test: its nearest hit of a ray (false: none) and the differentials there
        struct Surface
        {
            std::function<bool(const RayCast&, FacetIntersection&)> hit;
            std::function<SurfaceDifferentials(const RayCast&, const FacetIntersection&)> differentials;
        };

        static Surface surfaceOf(const Form& form)
        {
            return {
                [&form](const RayCast& cast, FacetIntersection& hit)
                { return form.findNearestIntersection(cast, nullptr, hit) < cast.maxDistance; },
                [&form](const RayCast& cast, const FacetIntersection& hit) { return form.differentialsAt(cast, hit); }
            };
        }

        static RayCast towards(const Float4& origin, const Float4& direction)
        {
            return RayCast{
                Ray{origin, direction}, cullingOrientationToMask(-1), Zero<Size2>(), static_cast<Float>(100)
            };
        }

        // Rays from a sphere of the radius around the origin to points around it. Beside each hit, two hits a step away
        // along the surface: the coordinates there must differ as the gradients say, and the normals turn by the mean
        // curvature. A hit whose neighbours lie on another face or beyond a seam doesn't count; of the others at least
        // the share must agree (the neighbours may lie beyond an edge that turns the normal but little).
        static void assertMatchesNearbyHits(
            const Surface& surface, const std::wstring& name, const double radius = 3.0, const bool curved = true,
            const double share = 0.97
        )
        {
            constexpr auto Step = 2e-3;
            constexpr auto Rays = 600;
            auto random = std::mt19937(7);
            auto uniform = std::uniform_real_distribution(-1.0, 1.0);
            auto counted = 0;
            auto agreeing = 0;
            auto curvatures = 0;
            auto agreeingCurvatures = 0;
            for (auto i = 0; i < Rays; ++i)
            {
                const auto vector = [&](const double scale)
                {
                    const auto a = uniform(random);
                    const auto b = uniform(random);
                    const auto c = uniform(random);
                    return Float4(static_cast<Float>(a * scale), static_cast<Float>(b * scale),
                                  static_cast<Float>(c * scale), Zero<Float>());
                };
                const auto origin = oneW(normalize3(vector(1.0)) * Float4(static_cast<Float>(radius)));
                const auto direction = normalize3(zeroW(vector(0.7) - origin));
                const auto cast = towards(origin, direction);
                FacetIntersection hit;
                if (!surface.hit(cast, hit) || !(dot3(hit.smoothedNormal, direction) < static_cast<Float>(-0.2)))
                {
                    continue;
                }
                const auto differentials = surface.differentials(cast, hit);
                const auto upright = std::abs(x(hit.smoothedNormal)) < Half<Float>() ? OneX<Float4>() : OneY<Float4>();
                const auto tangent = normalize3(cross3(hit.smoothedNormal, upright));
                auto turn = 0.0;
                auto neighbours = 0;
                for (const auto& way : {tangent, cross3(hit.smoothedNormal, tangent)})
                {
                    FacetIntersection next;
                    if (!surface.hit(towards(origin + way * Float4(static_cast<Float>(Step)), direction), next))
                    {
                        continue;
                    }
                    const auto along = zeroW(next.vertex - hit.vertex);
                    const auto length = static_cast<double>(length3(along));
                    const auto turned = zeroW(next.smoothedNormal - hit.smoothedNormal);
                    const auto off = abs(next.texCoords - hit.texCoords);
                    if (length > 8 * Step || length3(turned) > static_cast<Float>(0.05) || x(off) > Half<Float>()
                        || y(off) > Half<Float>())
                    {
                        continue;
                    }
                    ++counted;
                    ++neighbours;
                    const auto expectedU = static_cast<double>(dot3(differentials.uGradient, along));
                    const auto expectedV = static_cast<double>(dot3(differentials.vGradient, along));
                    const auto tolerance = 2e-5
                        + 0.03 * length
                            * static_cast<double>(length3(differentials.uGradient) + length3(differentials.vGradient));
                    if (std::abs(static_cast<double>(x(next.texCoords - hit.texCoords)) - expectedU) < tolerance
                        && std::abs(static_cast<double>(y(next.texCoords - hit.texCoords)) - expectedV) < tolerance)
                    {
                        ++agreeing;
                    }
                    turn += static_cast<double>(dot3(turned, along)) / (length * length);
                }
                if (neighbours == 2)
                {
                    ++curvatures;
                    const auto curvature = static_cast<double>(differentials.curvature);
                    if (std::abs(0.5 * turn - curvature) < 0.02 + 0.05 * std::abs(curvature))
                    {
                        ++agreeingCurvatures;
                    }
                }
            }
            const auto shares = L" (" + std::to_wstring(agreeing) + L" and " + std::to_wstring(agreeingCurvatures)
                + L" of " + std::to_wstring(counted) + L" and " + std::to_wstring(curvatures) + L")";
            Assert::IsTrue(counted > 100, (name + L": enough hits" + shares).c_str(), LINE_INFO());
            Assert::IsTrue(agreeing >= share * counted, (name + L": gradients" + shares).c_str(), LINE_INFO());
            if (curved)
            {
                Assert::IsTrue(
                    agreeingCurvatures >= share * curvatures, (name + L": curvature" + shares).c_str(), LINE_INFO()
                );
            }
        }

        static TransformInfo placement(const Float3& translation, const Float3& scale)
        {
            TransformInfo transform;
            transform.translation = translation;
            transform.scale = scale;
            transform.rotation = Float3(static_cast<Float>(20), static_cast<Float>(30), static_cast<Float>(40));
            return transform;
        }

        static Float real(const double value)
        {
            return static_cast<Float>(value);
        }

    public:
        TEST_METHOD(flatFormsMatchNearbyHits)
        {
            assertMatchesNearbyHits(surfaceOf(Box()), L"a box");
            assertMatchesNearbyHits(surfaceOf(Box(BoxTextureMapping::Spherical)), L"a box mapped from its center");
            assertMatchesNearbyHits(surfaceOf(Disc()), L"a disc");
            assertMatchesNearbyHits(surfaceOf(TruncatedPyramid()), L"a truncated pyramid");
            assertMatchesNearbyHits(surfaceOf(HexagonalPrism()), L"a hexagonal prism");
            assertMatchesNearbyHits(surfaceOf(TriangularPrism()), L"a triangular prism");
            assertMatchesNearbyHits(surfaceOf(Wedge()), L"a wedge");
            assertMatchesNearbyHits(surfaceOf(Octahedron()), L"an octahedron");
            assertMatchesNearbyHits(surfaceOf(Plane()), L"a plane");
        }

        TEST_METHOD(curvedFormsMatchNearbyHits)
        {
            assertMatchesNearbyHits(surfaceOf(Sphere()), L"a sphere");
            assertMatchesNearbyHits(surfaceOf(CappedCone(real(0.8), real(0.3))), L"a capped cone");
            assertMatchesNearbyHits(surfaceOf(CappedCone(real(0.7), real(0.7))), L"a cylinder");
            assertMatchesNearbyHits(surfaceOf(RoundCone(real(0.3), real(0.6))), L"a round cone");
            assertMatchesNearbyHits(surfaceOf(RoundCone(real(0.5), real(0.5))), L"a capsule");
            assertMatchesNearbyHits(
                surfaceOf(RoundBox(Float3(real(0.9), real(0.6), real(0.7)), real(0.3))), L"a round box"
            );
            assertMatchesNearbyHits(surfaceOf(RoundedCylinder(real(0.8), real(0.3))), L"a rounded cylinder");
            assertMatchesNearbyHits(surfaceOf(QuarticSphere()), L"a quartic sphere");
            assertMatchesNearbyHits(surfaceOf(Goursat(real(0.4))), L"Goursat's surface");
        }

        TEST_METHOD(ringsMatchNearbyHits)
        {
            assertMatchesNearbyHits(surfaceOf(Torus(real(0.3))), L"a torus");
            assertMatchesNearbyHits(surfaceOf(CappedTorus(real(0.2), real(2.0))), L"a capped torus");
            assertMatchesNearbyHits(surfaceOf(Link(real(0.5), real(0.2))), L"a link");
        }

        TEST_METHOD(aLatheMatchesNearbyHits)
        {
            // smoothed across its points, and with flat segments
            const std::vector profile{
                Float2(Zero<Float>(), NegativeOne<Float>()), Float2(real(0.7), real(-0.9)),
                Float2(real(0.8), real(-0.3)), Float2(real(0.4), real(0.3)), Float2(real(0.5), real(0.9)),
                Float2(Zero<Float>(), One<Float>())
            };
            assertMatchesNearbyHits(surfaceOf(Lathe(profile)), L"a lathe");
            assertMatchesNearbyHits(surfaceOf(Lathe(profile, Zero<Float>())), L"a lathe of flat segments");
        }

        // A sphere's mesh with its own texture coordinates and normals
        TEST_METHOD(aSmoothMeshMatchesNearbyHits)
        {
            constexpr auto Around = 32;
            constexpr auto Up = 16;
            const auto file = TempFile(".obj");
            {
                auto out = std::ofstream(file.path);
                for (auto j = 0; j <= Up; ++j)
                {
                    for (auto i = 0; i <= Around; ++i)
                    {
                        const auto polar = std::numbers::pi * j / Up;
                        const auto azimuth = 2.0 * std::numbers::pi * i / Around;
                        const auto px = std::sin(polar) * std::cos(azimuth);
                        const auto pz = -std::sin(polar) * std::sin(azimuth);
                        const auto py = -std::cos(polar);
                        out << "v " << px << ' ' << py << ' ' << pz << "\nvn " << px << ' ' << py << ' ' << pz
                            << "\nvt " << static_cast<double>(i) / Around << ' ' << static_cast<double>(j) / Up << '\n';
                    }
                }
                const auto corner = [](const int i, const int j)
                {
                    const auto index = std::to_string(j * (Around + 1) + i + 1);
                    return ' ' + index + '/' + index + '/' + index;
                };
                for (auto j = 0; j < Up; ++j)
                {
                    for (auto i = 0; i < Around; ++i)
                    {
                        out << 'f' << corner(i, j) << corner(i + 1, j) << corner(i + 1, j + 1) << '\n';
                        out << 'f' << corner(i, j) << corner(i + 1, j + 1) << corner(i, j + 1) << '\n';
                    }
                }
            }
            const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
            // neighbours across an edge of its facets differ: about a step per edge length of them
            assertMatchesNearbyHits(surfaceOf(*mesh), L"a mesh", 3.0, true, 0.9);
        }

        TEST_METHOD(csgFormsTakeTheirOperands)
        {
            const auto box = [] { return std::make_unique<Box>(); };
            const auto sphere = [] { return std::make_unique<Sphere>(); };
            // a dent in a box: the sphere's surface seen from inside, curved the other way
            const auto dent = placement(Float3(real(0.9), real(0.8), real(0.9)), Float3(real(0.7)));
            const auto node = CSGNode(CSGOperation::Difference, CSGOperand(box()), CSGOperand(sphere(), dent));
            assertMatchesNearbyHits(surfaceOf(node), L"a box less a sphere");

            const auto twice = CSGNode(
                CSGOperation::Union,
                CSGOperand(
                    std::make_unique<CSGNode>(CSGOperation::Difference, CSGOperand(box()), CSGOperand(sphere(), dent)),
                    placement(Zero<Float3>(), Float3(real(0.8)))
                ),
                CSGOperand(sphere(), placement(Float3(real(-0.8), real(-0.5), Zero<Float>()), Float3(real(0.6))))
            );
            assertMatchesNearbyHits(surfaceOf(twice), L"nested nodes");

            auto operands = std::vector<CSGLayerOperand>();
            operands.emplace_back(box(), TransformInfo(), false);
            operands.emplace_back(sphere(), dent, true);
            auto moved = TransformInfo();
            moved.translation = Float3(real(-0.8), real(0.9), Zero<Float>());
            moved.scale = Float3(real(0.5));
            operands.emplace_back(sphere(), moved, true);
            const auto layer = CSGLayer(std::move(operands));
            assertMatchesNearbyHits(surfaceOf(layer), L"a layer");
        }

        // In the scene's space, with the object's transform and its texture's
        TEST_METHOD(anObjectTakesItsTransforms)
        {
            const auto surfaceOfObject = [](const SceneObject& object)
            {
                return Surface{
                    [&object](const RayCast& cast, FacetIntersection& hit)
                    { return object.findNearestIntersection(cast, nullptr, hit) < cast.maxDistance; },
                    [&object](const RayCast& cast, const FacetIntersection& hit)
                    { return object.differentialsAt(cast, nullptr, hit); }
                };
            };
            auto object = SceneObject("object");
            object.setForm(std::make_unique<Sphere>());
            object.scale(Float3(real(0.6)));
            object.rotate(Float3(real(20), real(30), real(40)));
            object.scaleTexture(Float2(real(2), real(0.5)));
            object.rotateTexture(real(30));
            assertMatchesNearbyHits(surfaceOfObject(object), L"an object scaled alike");
            object.scale(Float3(real(1.5), real(0.7), One<Float>()));
            assertMatchesNearbyHits(surfaceOfObject(object), L"an object stretched", 3.0, false);
        }
    };
}
