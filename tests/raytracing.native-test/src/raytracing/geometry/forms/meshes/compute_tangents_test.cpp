#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/compute_tangents.h>
#include <raytracing/geometry/forms/meshes/facets.h>

#include <array>
#include <cmath>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        // A corner's normal (any length) and texture coordinates
        struct Corner
        {
            std::array<double, 3> normal;
            double u;
            double v;
        };

        // Facets with vertices of their own, corner by corner
        struct TangentMesh
        {
            std::vector<Float4> vertices;
            std::vector<UInt3> facetIndices;
            std::vector<FacetSurface> surfaces;

            void add(const std::array<std::array<double, 3>, 3>& positions, const std::array<Corner, 3>& corners)
            {
                const auto first = static_cast<UInt>(vertices.size());
                std::array<Float4, 3> normals;
                std::array<Float4, 3> texCoords;
                for (auto i = Zero<ASizeT>(); i < 3; ++i)
                {
                    const auto& p = positions[i];
                    vertices.emplace_back(
                        static_cast<Float>(p[0]), static_cast<Float>(p[1]), static_cast<Float>(p[2]), One<Float>()
                    );
                    const auto& n = corners[i].normal;
                    normals[i] = normalize3(Float4(
                        static_cast<Float>(n[0]), static_cast<Float>(n[1]), static_cast<Float>(n[2]), Zero<Float>()
                    ));
                    texCoords[i] = Float4(
                        static_cast<Float>(corners[i].u), static_cast<Float>(corners[i].v), Zero<Float>(), Zero<Float>()
                    );
                }
                facetIndices.emplace_back(first, first + One<UInt>(), first + Two<UInt>());
                surfaces.emplace_back(
                    FacetNormals{normals[0], normals[1], normals[2]},
                    FacetTexCoords4{texCoords[0], texCoords[1], texCoords[2]},
                    facetPlanes(facetCorners(vertices, facetIndices.back())).v0
                );
            }

            [[nodiscard]] std::vector<FacetTangents> tangents() const
            {
                return computeTangents(vertices, facetIndices, surfaces);
            }
        };

        // The tangent of a facet's corner
        Float4 ofCorner(const FacetTangents& facet, const int corner)
        {
            return facet.at(corner == 1 ? One<Float4>() : Zero<Float4>(), corner == 2 ? One<Float4>() : Zero<Float4>());
        }

        void assertTangent(
            const Float4& actual, const double ex, const double ey, const double ez, const double side,
            const wchar_t* const what, const double tolerance = 1e-5
        )
        {
            Assert::AreEqual(static_cast<Float>(ex), x(actual), static_cast<Float>(tolerance), what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(ey), y(actual), static_cast<Float>(tolerance), what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(ez), z(actual), static_cast<Float>(tolerance), what, LINE_INFO());
            Assert::AreEqual(static_cast<Float>(side), w(actual), what, LINE_INFO());
        }

        constexpr std::array<double, 3> Up{0, 0, 1};
        const auto Diagonal = std::sqrt(0.5);

        // Two facets joined at the y axis from (0, 0, 0) to (0, 1, 0): the left one level, u along x; the right one
        // rising by 45 degrees towards x, with u along it, or against it where it is mirrored (u falls again from the
        // edge on), or with u moved by an offset
        TangentMesh roof(const bool mirrored, const double offset, const std::array<double, 3>& rightNormal)
        {
            constexpr std::array<double, 3> edgeNormal{-0.38268343236508977, 0, 0.92387953251128674};
            TangentMesh mesh;
            mesh.add(
                {{{0, 0, 0}, {0, 1, 0}, {-1, 0, 0}}},
                {{{edgeNormal, 1, 0}, {edgeNormal, 1, 1}, {Up, 0, 0}}}
            );
            mesh.add(
                {{{0, 1, 0}, {0, 0, 0}, {1, 0, 1}}}, {{{rightNormal, 1 + offset, 1},
                                                       {rightNormal, 1 + offset, 0},
                                                       {{-Diagonal, 0, Diagonal}, (mirrored ? 0 : 2) + offset, 0}}}
            );
            return mesh;
        }

        constexpr std::array<double, 3> EdgeNormal{-0.38268343236508977, 0, 0.92387953251128674};
    }

    TEST_CLASS(ComputeTangentsTest)
    {
    public:
        TEST_METHOD(aFlatFacetsTangentIsTheDirectionOfU)
        {
            TangentMesh mesh;
            // u along x, v along y; then u along y, v against x; then v mirrored; the size of u doesn't count
            constexpr std::array<std::array<double, 3>, 3> positions{{{0, 0, 0}, {2, 0, 0}, {0, 3, 0}}};
            mesh.add(positions, {{{Up, 0, 0}, {Up, 0.5, 0}, {Up, 0, 4}}});
            mesh.add(positions, {{{Up, 0, 0}, {Up, 0, -1}, {Up, 1, 0}}});
            mesh.add(positions, {{{Up, 0, 1}, {Up, 1, 1}, {Up, 0, 0}}});
            const auto tangents = mesh.tangents();
            for (auto corner = 0; corner < 3; ++corner)
            {
                assertTangent(ofCorner(tangents[0], corner), 1, 0, 0, 1, L"u along x");
                assertTangent(ofCorner(tangents[1], corner), 0, 1, 0, 1, L"u along y");
                assertTangent(ofCorner(tangents[2], corner), 1, 0, 0, -1, L"mirrored: the side -1");
            }
            assertTangent(
                tangents[0].at(Float4(static_cast<Float>(0.3)), Float4(static_cast<Float>(0.4))), 1, 0, 0, 1,
                L"between the corners"
            );
        }

        TEST_METHOD(theTangentsAreAcrossTheCornersNormals)
        {
            // a normal tilted by 30 degrees towards u
            const std::array<double, 3> tilted{0.5, 0, std::sqrt(0.75)};
            TangentMesh mesh;
            mesh.add({{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}}, {{{tilted, 0, 0}, {Up, 1, 0}, {Up, 0, 1}}});
            const auto tangents = mesh.tangents();
            assertTangent(ofCorner(tangents[0], 0), std::sqrt(0.75), 0, -0.5, 1, L"30 degrees down");
            assertTangent(ofCorner(tangents[0], 1), 1, 0, 0, 1, L"the others level");
        }

        TEST_METHOD(facetsJoinedByAnEdgeShareItsTangents)
        {
            const auto tangents = roof(false, 0, EdgeNormal).tangents();
            // between the level facet's direction and the rising one's: across the normal at 22.5 degrees
            for (const auto& [facet, corner] : {std::array{0, 0}, {0, 1}, {1, 0}, {1, 1}})
            {
                assertTangent(
                    ofCorner(tangents[static_cast<ASizeT>(facet)], corner), 0.92387953251128674, 0,
                    0.38268343236508977, 1, L"the edge's corners"
                );
            }
            assertTangent(ofCorner(tangents[0], 2), 1, 0, 0, 1, L"the level facet's own corner");
            assertTangent(ofCorner(tangents[1], 2), Diagonal, 0, Diagonal, 1, L"the rising facet's own corner");
        }

        // Where a facet's texture coordinates jump or turn round, or the edge is sharp, each side keeps its own
        TEST_METHOD(seamsMirrorsAndSharpEdgesKeepTheirSidesApart)
        {
            // the direction of u on both sides, made perpendicular to one normal, is the same but for the sign: tell
            // the sides apart by turning the right facet's u in its plane as well
            const auto separate = [](const bool mirrored, const double offset, const std::array<double, 3>& normal)
            {
                auto mesh = roof(mirrored, offset, normal);
                // the right facet's far corner moved along y: its u direction turns
                mesh.vertices[5] = Float4(One<Float>(), One<Float>(), One<Float>(), One<Float>());
                return mesh.tangents();
            };
            const auto joined = separate(false, 0, EdgeNormal);
            Assert::IsTrue(
                vectorization::abs(y(ofCorner(joined[0], 0))) > static_cast<Float>(0.1), L"joined: the turned u counts",
                LINE_INFO()
            );
            assertTangent(
                ofCorner(separate(false, 5, EdgeNormal)[0], 0), 0.92387953251128674, 0, 0.38268343236508977, 1,
                L"a seam: other texture coordinates"
            );
            const auto mirrored = separate(true, 0, EdgeNormal);
            assertTangent(
                ofCorner(mirrored[0], 0), 0.92387953251128674, 0, 0.38268343236508977, 1, L"a mirrored neighbour"
            );
            Assert::AreEqual(NegativeOne<Float>(), w(ofCorner(mirrored[1], 0)), L"of the other side", LINE_INFO());
            assertTangent(
                ofCorner(separate(false, 0, {-Diagonal, 0, Diagonal})[0], 0), 0.92387953251128674, 0,
                0.38268343236508977, 1, L"a sharp edge: other normals"
            );
        }

        TEST_METHOD(facetsCountByTheirAnglesAtTheVertex)
        {
            // around the origin, joined by the y axis: a right angle with u = x and v = y, and 45 degrees with u = x
            // and v = x + y, whose u grows at the same v along (1, -1)
            TangentMesh turned;
            turned.add({{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}}, {{{Up, 0, 0}, {Up, 1, 0}, {Up, 0, 1}}});
            turned.add({{{0, 0, 0}, {0, 1, 0}, {-1, 1, 0}}}, {{{Up, 0, 0}, {Up, 0, 1}, {Up, -1, 0}}});
            const auto weighted = turned.tangents();
            // 90 degrees of (1, 0) and 45 of (1, -1) / sqrt(2)
            const auto ex = 2 + Diagonal;
            const auto ey = -Diagonal;
            const auto length = std::sqrt(ex * ex + ey * ey);
            assertTangent(ofCorner(weighted[0], 0), ex / length, ey / length, 0, 1, L"two parts to one");
            assertTangent(ofCorner(weighted[1], 0), ex / length, ey / length, 0, 1, L"the same for both facets");
        }

        TEST_METHOD(aFacetWithoutTextureAreaHasNoTangent)
        {
            // joined to a good one: that one keeps its own
            TangentMesh mesh;
            mesh.add({{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}}, {{{Up, 0, 0}, {Up, 1, 0}, {Up, 0, 1}}});
            mesh.add({{{0, 1, 0}, {1, 0, 0}, {1, 1, 0}}}, {{{Up, 0, 1}, {Up, 1, 0}, {Up, 0.5, 0.5}}});
            const auto tangents = mesh.tangents();
            for (auto corner = 0; corner < 3; ++corner)
            {
                assertTangent(ofCorner(tangents[0], corner), 1, 0, 0, 1, L"the good facet");
                assertTangent(ofCorner(tangents[1], corner), 0, 0, 0, 0, L"no direction: none");
            }
            Assert::IsTrue(TangentMesh{}.tangents().empty(), L"no facets", LINE_INFO());
        }

        // A globe in longitude and latitude: by the symmetry around each vertex the means lie along the parallels
        TEST_METHOD(aGlobesTangentsRunAlongItsParallels)
        {
            constexpr auto Pi = 3.14159265358979323846;
            constexpr auto Turns = 48;
            constexpr auto Rings = 24;
            const auto at = [](const int turn, const int ring)
            {
                const auto longitude = 2 * Pi * turn / Turns;
                const auto latitude = Pi * (ring - Rings / 2) / Rings;
                return std::array<double, 3>{
                    std::cos(latitude) * std::cos(longitude), std::cos(latitude) * std::sin(longitude),
                    std::sin(latitude)
                };
            };
            TangentMesh mesh;
            const auto add = [&](const std::array<std::array<int, 2>, 3>& points)
            {
                std::array<std::array<double, 3>, 3> positions{};
                std::array<Corner, 3> corners{};
                for (auto i = Zero<ASizeT>(); i < 3; ++i)
                {
                    positions[i] = at(points[i][0], points[i][1]);
                    corners[i] = {
                        positions[i], static_cast<double>(points[i][0]) / Turns,
                        static_cast<double>(points[i][1]) / Rings
                    };
                }
                mesh.add(positions, corners);
            };
            // each quad's diagonals in turn, so that the mesh is symmetric around its vertices
            for (auto ring = 1; ring + 2 < Rings; ++ring)
            {
                for (auto turn = 0; turn < Turns; ++turn)
                {
                    const auto r = ring + 1;
                    const auto t = turn + 1;
                    if ((ring + turn) % 2 == 0)
                    {
                        add({{{turn, ring}, {t, ring}, {t, r}}});
                        add({{{turn, ring}, {t, r}, {turn, r}}});
                    }
                    else
                    {
                        add({{{turn, ring}, {t, ring}, {turn, r}}});
                        add({{{t, ring}, {t, r}, {turn, r}}});
                    }
                }
            }
            const auto tangents = mesh.tangents();
            auto checked = 0;
            for (auto facet = Zero<ASizeT>(); facet < tangents.size(); ++facet)
            {
                for (auto corner = 0; corner < 3; ++corner)
                {
                    const auto& p = mesh.vertices[3 * facet + static_cast<ASizeT>(corner)];
                    const auto u = vectorization::atan2(x(p), y(p));
                    // not at the seam and the rims, where a side is missing
                    if (vectorization::abs(u) < static_cast<Float>(0.1)
                        || vectorization::abs(z(p)) > static_cast<Float>(0.95))
                    {
                        continue;
                    }
                    ++checked;
                    assertTangent(
                        ofCorner(tangents[facet], corner), -std::sin(static_cast<double>(u)),
                        std::cos(static_cast<double>(u)), 0, 1, L"along the parallel", 2e-3
                    );
                }
            }
            Assert::IsTrue(checked > 4000, L"most corners", LINE_INFO());
        }
    };
}
