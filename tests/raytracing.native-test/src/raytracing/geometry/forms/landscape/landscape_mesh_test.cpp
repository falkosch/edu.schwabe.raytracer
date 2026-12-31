#include "raytracing_tests.h"

#include "../form_ray_checks.h"

#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include <raytracing/geometry/forms/meshes/facets.h>
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <tuple>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] std::unique_ptr<Mesh> meshOf(const HeightGrid& ground, const Float depth)
        {
            return Mesh::buildLandscapeMesh(
                ground, depth, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }
    }

    TEST_CLASS(LandscapeMeshTest)
    {
        TEST_METHOD(isAClosedBlockUnderTheGround)
        {
            LandscapeParameters parameters;
            parameters.size = Float2(static_cast<Float>(6), static_cast<Float>(4));
            for (const auto resolution : {1u, 2u, 33u})
            {
                parameters.resolution = resolution;
                const auto ground = generateLandscape(parameters);
                const auto mesh = meshOf(ground, static_cast<Float>(0.25));
                const auto columns = ground.getColumns() - One<ASizeT>();
                const auto rows = ground.getRows() - One<ASizeT>();
                Assert::AreEqual(
                    static_cast<ASizeT>(2) * columns * rows + static_cast<ASizeT>(6) * (columns + rows),
                    mesh->getFaceCount(), L"its facets", LINE_INFO()
                );
                Assert::IsTrue(mesh->isSolid(), L"a solid", LINE_INFO());

                const auto& bounds = mesh->getBounding();
                constexpr auto tolerance = static_cast<Float>(1e-5);
                Assert::AreEqual(static_cast<Float>(-3), x(bounds.minimum), tolerance, L"left", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(2), z(bounds.maximum), tolerance, L"front", LINE_INFO());
                Assert::AreEqual(ground.highest(), y(bounds.maximum), tolerance, L"the highest", LINE_INFO());
                Assert::AreEqual(
                    ground.lowest() - static_cast<Float>(0.25), y(bounds.minimum), tolerance, L"the bottom", LINE_INFO()
                );

                // the set-up takes the builder's word that the surface is closed
                std::vector<Float4> corners;
                std::vector<UInt3> indices;
                for (const auto& facet : mesh->getFacets())
                {
                    const auto first = static_cast<UInt_32>(corners.size());
                    corners.insert(corners.end(), {facet.v0, facet.v1, facet.v2});
                    indices.emplace_back(first, first + 1u, first + 2u);
                }
                Assert::IsTrue(isClosedSurface(corners, indices), L"closed", LINE_INFO());
                // its facets face outwards: a ray from below meets the bottom, one from the side the side
                for (const auto& direction : {OneX<Float4>(), OneY<Float4>(), OneZ<Float4>()})
                {
                    for (const auto& towards : {direction, -direction})
                    {
                        const auto middle = Float4(
                            static_cast<Float>(0.1), ground.lowest() - static_cast<Float>(0.1), static_cast<Float>(0.2),
                            One<Float>()
                        );
                        const auto hit = nearestHit(
                            *mesh, rayCast(middle - Float4(static_cast<Float>(20)) * towards, towards)
                        );
                        Assert::IsTrue(dot3(hit.msSurfaceNormal, towards) < Zero<Float>(), L"outwards", LINE_INFO());
                    }
                }
            }
        }

        TEST_METHOD(theTextureLiesOnceOverTheGround)
        {
            LandscapeParameters parameters;
            parameters.resolution = 40;
            const auto mesh = meshOf(generateLandscape(parameters), One<Float>());
            for (const auto& [px, pz, u, v] : {std::tuple{-4.9, 4.9, 0.01, 0.01}, {4.9, 4.9, 0.99, 0.01},
                                               {-4.9, -4.9, 0.01, 0.99}, {0.0, 0.0, 0.5, 0.5}})
            {
                const auto hit = nearestHit(
                    *mesh, rayCast(
                        Float4(static_cast<Float>(px), static_cast<Float>(50), static_cast<Float>(pz), One<Float>()),
                        -OneY<Float4>()
                    )
                );
                Assert::AreEqual(static_cast<Float>(u), x(hit.texCoords), static_cast<Float>(2e-3), L"u", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(v), y(hit.texCoords), static_cast<Float>(2e-3), L"v", LINE_INFO());
                Assert::IsTrue(y(hit.msSurfaceNormal) > Zero<Float>(), L"up", LINE_INFO());
            }
        }
    };
}
