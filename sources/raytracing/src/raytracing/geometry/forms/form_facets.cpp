#include "raytracing/geometry/forms/form_facets.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/CappedCone.h"
#include "raytracing/geometry/forms/CappedTorus.h"
#include "raytracing/geometry/forms/Goursat.h"
#include "raytracing/geometry/forms/Lathe.h"
#include "raytracing/geometry/forms/Link.h"
#include "raytracing/geometry/forms/QuarticSphere.h"
#include "raytracing/geometry/forms/RoundBox.h"
#include "raytracing/geometry/forms/RoundCone.h"
#include "raytracing/geometry/forms/RoundedCylinder.h"
#include "raytracing/geometry/forms/SlabSolid.h"
#include "raytracing/geometry/forms/Sphere.h"
#include "raytracing/geometry/forms/Torus.h"
#include "raytracing/geometry/forms/TruncatedPyramid.h"
#include "raytracing/geometry/forms/csg/csg_facets.h"
#include "raytracing/geometry/forms/goursat_facets.h"
#include "raytracing/geometry/forms/lathe_facets.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"

#include <array>
#include <cmath>
#include <functional>

namespace raytracer
{
    namespace
    {
        // the least steps around a full turn
        constexpr ASizeT LeastDetail = 4;

        // The smallest squared area of a facet per its longest edge's fourth power: a product of rounded terms isn't 0
        // where two of its corners are one point
        constexpr auto Sliver = static_cast<Float>(1e-10);

        // A profile's point lies on the axis up to this share of its largest radius
        constexpr auto OnAxis = static_cast<Float>(1e-5);

        // The steps around Goursat's octants and their rings per the steps around a full turn, and the most around
        constexpr ASizeT GoursatMostAround = 48;
        constexpr ASizeT GoursatDetailPerRing = 12;

        // Adds the triangle, turned so that it faces along outwards; none without an area
        void addFacing(
            std::vector<Facet>& facets, const Float4& a, const Float4& b, const Float4& c, const Float4& outwards
        )
        {
            const auto first = zeroW(b - a);
            const auto second = zeroW(c - a);
            const auto normal = cross3(first, second);
            const auto longest = max(dot3(first, first), dot3(second, second));
            if (!(dot3(normal, normal) > Sliver * longest * longest))
            {
                return;
            }
            if (dot3(normal, outwards) < Zero<Float>())
            {
                facets.emplace_back(a, c, b);
            }
            else
            {
                facets.emplace_back(a, b, c);
            }
        }

        // A profile turned around the axis along y through the center: its points (radius, height) up the outside of
        // the solid, counterclockwise around its inside in the plane of the radius and the height
        [[nodiscard]] std::vector<Facet>
        revolvedFacets(const std::vector<Float2>& profile, const ASizeT around, const Float4& center)
        {
            // the directions across the axis at the steps, the first one again at the end
            std::vector<Float4> directions;
            for (auto step = Zero<ASizeT>(); step <= around; ++step)
            {
                const auto angle =
                    Two<Float>() * Pi<Float>() * static_cast<Float>(step % around) / static_cast<Float>(around);
                directions.emplace_back(std::cos(angle), Zero<Float>(), std::sin(angle), Zero<Float>());
            }

            // a point on the axis is there exactly: its facets have no area
            auto widest = Zero<Float>();
            for (const auto& point : profile)
            {
                widest = max(widest, x(point));
            }
            const auto onAxis = [widest](const Float2& point)
            {
                return x(point) > OnAxis * widest ? point : Float2(Zero<Float>(), y(point));
            };

            std::vector<Facet> facets;
            for (auto index = One<ASizeT>(); index < profile.size(); ++index)
            {
                const auto from = onAxis(profile[index - 1]);
                const auto to = onAxis(profile[index]);
                // outwards is to the right of the way
                const auto outRadius = y(to) - y(from);
                const auto outHeight = x(from) - x(to);
                const auto fromHeight = multiplyAdd(OneY<Float4>(), Float4(y(from)), center);
                const auto toHeight = multiplyAdd(OneY<Float4>(), Float4(y(to)), center);
                for (auto step = Zero<ASizeT>(); step < around; ++step)
                {
                    const auto& first = directions[step];
                    const auto& second = directions[step + 1];
                    const auto a = multiplyAdd(first, Float4(x(from)), fromHeight);
                    const auto b = multiplyAdd(second, Float4(x(from)), fromHeight);
                    const auto c = multiplyAdd(second, Float4(x(to)), toHeight);
                    const auto d = multiplyAdd(first, Float4(x(to)), toHeight);
                    const auto outwards =
                        multiplyAdd(first + second, Float4(outRadius), OneY<Float4>() * Float4(outHeight));
                    addFacing(facets, a, b, c, outwards);
                    addFacing(facets, a, c, d, outwards);
                }
            }
            return facets;
        }

        // The points of an arc in the plane of the radius and the height, around (radius, height) from the elevation
        // from to the elevation to, in so many steps: added to the profile
        void addArc(
            std::vector<Float2>& profile, const Float2& around, const Float radius, const Float from, const Float to,
            const ASizeT steps
        )
        {
            for (auto step = Zero<ASizeT>(); step <= steps; ++step)
            {
                const auto elevation = from + (to - from) * static_cast<Float>(step) / static_cast<Float>(steps);
                profile.push_back(around + Float2(radius * std::cos(elevation), radius * std::sin(elevation)));
            }
        }

        // The steps of an arc over the angle, of so many around a full turn, at least one
        [[nodiscard]] ASizeT arcSteps(const Float angle, const ASizeT detail) noexcept
        {
            const auto steps = std::ceil(
                vectorization::abs(angle) * static_cast<Float>(detail) / (Two<Float>() * Pi<Float>())
                - static_cast<Float>(1e-3)
            );
            return max(static_cast<ASizeT>(max(steps, One<Float>())), One<ASizeT>());
        }

        // A ring of points around the center, in the plane of across and up
        [[nodiscard]] std::vector<Float4> ringOf(
            const Float4& center, const Float4& across, const Float4& up, const Float radius, const ASizeT steps
        )
        {
            std::vector<Float4> ring;
            for (auto step = Zero<ASizeT>(); step < steps; ++step)
            {
                const auto angle = Two<Float>() * Pi<Float>() * static_cast<Float>(step) / static_cast<Float>(steps);
                ring.push_back(
                    center + across * Float4(radius * std::cos(angle)) + up * Float4(radius * std::sin(angle))
                );
            }
            return ring;
        }

        // The facets of a tube between its rings of points, each around its center: from each ring to the next, and
        // from the last to the first where the tube is closed
        [[nodiscard]] std::vector<Facet> tubeFacets(
            const std::vector<std::vector<Float4>>& rings, const std::vector<Float4>& centers, const bool closed
        )
        {
            std::vector<Facet> facets;
            const auto count = rings.size();
            for (auto ring = Zero<ASizeT>(); ring + (closed ? Zero<ASizeT>() : One<ASizeT>()) < count; ++ring)
            {
                const auto next = (ring + One<ASizeT>()) % count;
                const auto middle = Half<Float4>() * (centers[ring] + centers[next]);
                const auto steps = rings[ring].size();
                for (auto step = Zero<ASizeT>(); step < steps; ++step)
                {
                    const auto after = (step + One<ASizeT>()) % steps;
                    const auto& a = rings[ring][step];
                    const auto& b = rings[ring][after];
                    const auto& c = rings[next][after];
                    const auto& d = rings[next][step];
                    const auto outwards = zeroW(Half<Float4>() * (a + c) - middle);
                    addFacing(facets, a, b, c, outwards);
                    addFacing(facets, a, c, d, outwards);
                }
            }
            return facets;
        }

        // The faces of a box of these coordinates along x, y and z, a facet pair per cell of their grids, its points
        // moved onto the surface of a convex solid around the origin
        [[nodiscard]] std::vector<Facet> cubeFacets(
            const std::array<std::vector<Float>, 3>& coordinates, const std::function<Float4(const Float4&)>& onSurface
        )
        {
            std::vector<Facet> facets;
            for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
            {
                const auto u = (axis + One<ASizeT>()) % 3;
                const auto v = (axis + Two<ASizeT>()) % 3;
                for (const auto fixed : {coordinates[axis].front(), coordinates[axis].back()})
                {
                    const auto pointAt = [&](const ASizeT i, const ASizeT j)
                    {
                        Float point[3];
                        point[axis] = fixed;
                        point[u] = coordinates[u][i];
                        point[v] = coordinates[v][j];
                        return onSurface(Float4(point[0], point[1], point[2], One<Float>()));
                    };
                    for (auto i = One<ASizeT>(); i < coordinates[u].size(); ++i)
                    {
                        for (auto j = One<ASizeT>(); j < coordinates[v].size(); ++j)
                        {
                            const auto a = pointAt(i - 1, j - 1);
                            const auto b = pointAt(i, j - 1);
                            const auto c = pointAt(i, j);
                            const auto d = pointAt(i - 1, j);
                            const auto outwards = zeroW(a + b + c + d);
                            addFacing(facets, a, b, c, outwards);
                            addFacing(facets, a, c, d, outwards);
                        }
                    }
                }
            }
            return facets;
        }

        // The triangles of the solids' faces as corner indices, counterclockwise seen from outside. A corner's bits are
        // the sides of x, y and z it lies on.
        constexpr ASizeT BoxFaces[6][4] = {
            {1, 3, 7, 5}, {0, 4, 6, 2}, {2, 6, 7, 3}, {0, 1, 5, 4}, {4, 5, 7, 6}, {0, 2, 3, 1}
        };

        // The facets of the solid between two rectangles in the planes y = -1 and y = 1 of these half sizes (x, z)
        [[nodiscard]] std::vector<Facet> solidFacets(const Float2& bottom, const Float2& top)
        {
            Float4 corners[8];
            for (auto corner = Zero<ASizeT>(); corner < 8; ++corner)
            {
                const auto side = [corner](const ASizeT axis)
                {
                    return (corner >> axis) & One<ASizeT>() ? One<Float>() : NegativeOne<Float>();
                };
                const auto& half = side(1) > Zero<Float>() ? top : bottom;
                corners[corner] = Float4(side(0) * x(half), side(1), side(2) * y(half), One<Float>());
            }
            std::vector<Facet> facets;
            for (const auto& face : BoxFaces)
            {
                facets.emplace_back(corners[face[0]], corners[face[1]], corners[face[2]]);
                facets.emplace_back(corners[face[2]], corners[face[3]], corners[face[0]]);
            }
            return facets;
        }

        [[nodiscard]] std::vector<Facet> sphereFacets(const Sphere& sphere, const ASizeT detail)
        {
            const auto radius = w(sphere.bounding.centerRadius);
            std::vector<Float2> profile;
            addArc(
                profile, Zero<Float2>(), radius, -Half<Float>() * Pi<Float>(), Half<Float>() * Pi<Float>(),
                max(detail / 2, Two<ASizeT>())
            );
            return revolvedFacets(profile, detail, oneW(sphere.bounding.centerRadius));
        }

        [[nodiscard]] std::vector<Facet> roundConeFacets(const RoundConeGeometry& cone, const ASizeT detail)
        {
            // the spheres as the test has them: one alone where it holds the other
            const auto bottomRadius = std::sqrt(y(cone.squaredRadii));
            const auto topRadius = std::sqrt(z(cone.squaredRadii));
            const auto quarterTurn = Half<Float>() * Pi<Float>();
            const auto elevation = x(cone.meridian);
            std::vector<Float2> profile;
            addArc(
                profile, Float2(Zero<Float>(), x(cone.centers)), bottomRadius, -quarterTurn, elevation,
                arcSteps(elevation + quarterTurn, detail)
            );
            addArc(
                profile, Float2(Zero<Float>(), y(cone.centers)), topRadius, elevation, quarterTurn,
                arcSteps(quarterTurn - elevation, detail)
            );
            return revolvedFacets(profile, detail, OneW<Float4>());
        }

        [[nodiscard]] std::vector<Facet>
        roundedCylinderFacets(const RoundedCylinderGeometry& cylinder, const ASizeT detail)
        {
            const auto quarterTurn = Half<Float>() * Pi<Float>();
            const auto core = cylinder.radius - cylinder.rounding;
            const auto height = One<Float>() - cylinder.rounding;
            const auto steps = max(detail / 4, One<ASizeT>());
            std::vector<Float2> profile{Float2(Zero<Float>(), NegativeOne<Float>())};
            addArc(profile, Float2(core, -height), cylinder.rounding, -quarterTurn, Zero<Float>(), steps);
            addArc(profile, Float2(core, height), cylinder.rounding, Zero<Float>(), quarterTurn, steps);
            profile.emplace_back(Zero<Float>(), One<Float>());
            return revolvedFacets(profile, detail, OneW<Float4>());
        }

        [[nodiscard]] std::vector<Facet> torusFacets(const TorusGeometry& torus, const ASizeT detail)
        {
            std::vector<Float2> profile;
            addArc(
                profile, Float2(torus.majorRadius(), Zero<Float>()), torus.tubeRadius, Zero<Float>(),
                Two<Float>() * Pi<Float>(), max(detail / 2, LeastDetail)
            );
            // closed exactly
            profile.back() = profile.front();
            return revolvedFacets(profile, detail, OneW<Float4>());
        }

        [[nodiscard]] std::vector<Facet> cappedTorusFacets(const CappedTorusGeometry& torus, const ASizeT detail)
        {
            const auto major = torus.majorRadius();
            const auto tube = torus.tubeRadius;
            const auto around = max(detail / 2, LeastDetail);
            const auto closed = torus.halfAngle > Pi<Float>() - static_cast<Float>(1e-3);
            const auto along = arcSteps(Two<Float>() * torus.halfAngle, detail);
            const auto capSteps = max(detail / 8, One<ASizeT>());
            // towards the tube's center at an angle from -z, and along the tube there
            const auto acrossAt = [](const Float angle)
            {
                return Float4(std::sin(angle), Zero<Float>(), -std::cos(angle), Zero<Float>());
            };
            const auto alongAt = [](const Float angle)
            {
                return Float4(std::cos(angle), Zero<Float>(), std::sin(angle), Zero<Float>());
            };
            std::vector<std::vector<Float4>> rings;
            std::vector<Float4> centers;
            const auto addRing = [&](const Float angle, const Float beyond, const Float radius)
            {
                const auto center =
                    OneW<Float4>() + acrossAt(angle) * Float4(major) + alongAt(angle) * Float4(beyond);
                rings.push_back(ringOf(center, acrossAt(angle), OneY<Float4>(), radius, around));
                centers.push_back(center);
            };
            // a round end: the rings of a half sphere beyond the tube's end
            const auto addCap = [&](const Float angle, const Float direction, const ASizeT step)
            {
                const auto elevation =
                    Half<Float>() * Pi<Float>() * static_cast<Float>(step) / static_cast<Float>(capSteps);
                addRing(angle, direction * tube * std::sin(elevation), tube * std::cos(elevation));
            };
            if (!closed)
            {
                for (auto step = capSteps; step > Zero<ASizeT>(); --step)
                {
                    addCap(-torus.halfAngle, NegativeOne<Float>(), step);
                }
            }
            for (auto step = Zero<ASizeT>(); step + (closed ? One<ASizeT>() : Zero<ASizeT>()) <= along; ++step)
            {
                const auto angle = torus.halfAngle
                    * (Two<Float>() * static_cast<Float>(step) / static_cast<Float>(along) - One<Float>());
                addRing(angle, Zero<Float>(), tube);
            }
            if (!closed)
            {
                for (auto step = One<ASizeT>(); step <= capSteps; ++step)
                {
                    addCap(torus.halfAngle, One<Float>(), step);
                }
            }
            return tubeFacets(rings, centers, closed);
        }

        [[nodiscard]] std::vector<Facet> linkFacets(const LinkGeometry& link, const ASizeT detail)
        {
            const auto around = max(detail / 2, LeastDetail);
            const auto halfTurn = max(detail / 2, Two<ASizeT>());
            std::vector<std::vector<Float4>> rings;
            std::vector<Float4> centers;
            // the half circle towards +x, then the one towards -x: the straight parts are the facets between them
            for (const auto side : {One<Float>(), NegativeOne<Float>()})
            {
                for (auto step = Zero<ASizeT>(); step <= halfTurn; ++step)
                {
                    const auto angle = Pi<Float>()
                        * (static_cast<Float>(step) / static_cast<Float>(halfTurn) - Half<Float>()
                           + (side < Zero<Float>() ? One<Float>() : Zero<Float>()));
                    const auto across = Float4(std::cos(angle), Zero<Float>(), std::sin(angle), Zero<Float>());
                    const auto center = OneW<Float4>() + OneX<Float4>() * Float4(side * link.halfLength())
                        + across * Float4(link.majorRadius());
                    rings.push_back(ringOf(center, across, OneY<Float4>(), link.tubeRadius, around));
                    centers.push_back(center);
                }
            }
            return tubeFacets(rings, centers, true);
        }

        [[nodiscard]] std::vector<Facet> roundBoxFacets(const RoundBoxGeometry& box, const ASizeT detail)
        {
            // the flat faces between the core's planes, the rounding in even angles on both sides
            const auto steps = max(detail / 8, One<ASizeT>());
            const auto core = zeroW(box.core);
            const auto coordinatesAlong = [&](const Float coreHalf, const Float half)
            {
                std::vector<Float> coordinates{-half};
                for (const auto side : {NegativeOne<Float>(), One<Float>()})
                {
                    for (auto step = Zero<ASizeT>(); step < steps; ++step)
                    {
                        // towards the middle on the low side, away from it on the high one
                        const auto turned = side < Zero<Float>() ? steps - One<ASizeT>() - step : step;
                        const auto angle = static_cast<Float>(0.25) * Pi<Float>() * static_cast<Float>(turned)
                            / static_cast<Float>(steps);
                        coordinates.push_back(side * (coreHalf + box.radius * std::tan(angle)));
                    }
                }
                coordinates.push_back(half);
                return coordinates;
            };
            const std::array<std::vector<Float>, 3> coordinates{
                coordinatesAlong(x(box.core), x(box.halfExtents)), coordinatesAlong(y(box.core), y(box.halfExtents)),
                coordinatesAlong(z(box.core), z(box.halfExtents))
            };
            return cubeFacets(coordinates, [&](const Float4& point)
            {
                const auto nearest = max(min(zeroW(point), core), -core);
                const auto beyond = zeroW(point) - nearest;
                const auto distance = length3(beyond);
                return distance > Zero<Float>() ? oneW(multiplyAdd(beyond, Float4(box.radius / distance), nearest))
                                                : point;
            });
        }

        [[nodiscard]] std::vector<Facet> quarticSphereFacets(const ASizeT detail)
        {
            // even angles as seen from the middle
            const auto steps = max(detail / 4, Two<ASizeT>());
            std::vector<Float> along;
            for (auto step = Zero<ASizeT>(); step <= steps; ++step)
            {
                along.push_back(std::tan(
                    Half<Float>() * Pi<Float>() * (static_cast<Float>(step) / static_cast<Float>(steps) - Half<Float>())
                ));
            }
            along.front() = NegativeOne<Float>();
            along.back() = One<Float>();
            return cubeFacets({along, along, along}, [](const Float4& point)
            {
                const auto squares = zeroW(point * point);
                return oneW(zeroW(point) / Float4(std::sqrt(std::sqrt(dot3(squares, squares)))));
            });
        }
    }

    std::vector<Facet> formFacets(const Form& form, const ASizeT detail)
    {
        const auto steps = max(detail, LeastDetail);
        if (dynamic_cast<const Box*>(&form))
        {
            return solidFacets(One<Float2>(), One<Float2>());
        }
        if (const auto* const pyramid = dynamic_cast<const TruncatedPyramid*>(&form))
        {
            return solidFacets(pyramid->geometry.bottomHalfSize, pyramid->geometry.topHalfSize);
        }
        if (const auto* const solid = dynamic_cast<const SlabSolid*>(&form))
        {
            std::vector<Facet> facets;
            for (const auto& face : solid->geometry.faces)
            {
                for (auto corner = 2 * One<ASizeT>(); corner < face.cornerCount; ++corner)
                {
                    facets.emplace_back(face.corners[0], face.corners[corner - 1], face.corners[corner]);
                }
            }
            return facets;
        }
        if (const auto* const mesh = dynamic_cast<const Mesh*>(&form))
        {
            return mesh->getCoveredFacets();
        }
        if (const auto* const sphere = dynamic_cast<const Sphere*>(&form))
        {
            return sphereFacets(*sphere, steps);
        }
        if (const auto* const cone = dynamic_cast<const CappedCone*>(&form))
        {
            return revolvedFacets(
                {Float2(Zero<Float>(), NegativeOne<Float>()), Float2(cone->geometry.bottomRadius, NegativeOne<Float>()),
                 Float2(cone->geometry.topRadius, One<Float>()), Float2(Zero<Float>(), One<Float>())},
                steps, OneW<Float4>()
            );
        }
        if (const auto* const roundCone = dynamic_cast<const RoundCone*>(&form))
        {
            return roundConeFacets(roundCone->geometry, steps);
        }
        if (const auto* const cylinder = dynamic_cast<const RoundedCylinder*>(&form))
        {
            return roundedCylinderFacets(cylinder->geometry, steps);
        }
        if (const auto* const cappedTorus = dynamic_cast<const CappedTorus*>(&form))
        {
            return cappedTorusFacets(cappedTorus->geometry, steps);
        }
        if (const auto* const torus = dynamic_cast<const Torus*>(&form))
        {
            return torusFacets(torus->geometry, steps);
        }
        if (const auto* const link = dynamic_cast<const Link*>(&form))
        {
            return linkFacets(link->geometry, steps);
        }
        if (const auto* const roundBox = dynamic_cast<const RoundBox*>(&form))
        {
            return roundBoxFacets(roundBox->geometry, steps);
        }
        if (dynamic_cast<const QuarticSphere*>(&form))
        {
            return quarticSphereFacets(steps);
        }
        if (const auto* const goursat = dynamic_cast<const Goursat*>(&form))
        {
            return goursatFacets(
                *goursat, clamp(steps / 2, LeastDetail, GoursatMostAround),
                max(steps / GoursatDetailPerRing, One<ASizeT>())
            );
        }
        if (const auto* const lathe = dynamic_cast<const Lathe*>(&form))
        {
            return latheFacets(*lathe, steps);
        }
        if (const auto* const node = dynamic_cast<const CSGNode*>(&form))
        {
            return csgFacets(*node, steps);
        }
        if (const auto* const layer = dynamic_cast<const CSGLayer*>(&form))
        {
            return csgFacets(*layer, steps);
        }
        return {};
    }
}
