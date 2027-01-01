#include "intersection_benchmarks.h"
#include "time_stamp.h"

#include <chrono>
#include <cmath>
#include <memory>
#include <intrin.h>
#include <logging.h>
#include <string>
#include <utility>
#include <vector>

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Lathe.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Wedge.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace primitives;
using namespace raytracer;

namespace benchmarks
{
  namespace
  {
    // keeps the timed loops from being optimized away
    volatile double sink{};

    [[nodiscard]] ARCH_NOINLINE bool
    benchmarkAABBOverlaps(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations) noexcept
    {
      auto boundingBox1 = AxisAlignedBoundingBox(
          oneW(NegativeOne<Float4>()), Float4(Two<Float>(), One<Float>(), One<Float>(), One<Float>())
      );
      const auto boundingBox2 = AxisAlignedBoundingBox(
          Float4(NegativeOne<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>()),
          Float4(One<Float>(), One<Float>(), Two<Float>(), One<Float>())
      );

      auto dummy = Float4::VectorBoolType();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        boundingBox1.minimum = replaceX(boundingBox1.minimum, x(-boundingBox1.minimum));
        dummy = dummy | overlaps(rayCasts[0], boundingBox1, boundingBox2);
        dummy = dummy | overlaps(rayCasts[1], boundingBox1, boundingBox2);
        dummy = dummy | overlaps(rayCasts[2], boundingBox1, boundingBox2);
        dummy = dummy | overlaps(rayCasts[3], boundingBox1, boundingBox2);
      }
      return allTrue(dummy);
    }

    [[nodiscard]] ARCH_NOINLINE Float
    benchmarkAABB(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations) noexcept
    {
      auto boundingBox = AxisAlignedBoundingBox(
          oneW(NegativeOne<Float4>()), Float4(Two<Float>(), One<Float>(), One<Float>(), One<Float>())
      );

      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        boundingBox.minimum = replaceX(boundingBox.minimum, x(-boundingBox.minimum));
        dummy += nearestIntersection(rayCasts[0], boundingBox, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[1], boundingBox, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[2], boundingBox, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[3], boundingBox, MaskAll<Size2::ValueType>());
      }
      return dummy;
    }

    [[nodiscard]] ARCH_NOINLINE Float
    benchmarkSphere(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations) noexcept
    {
      auto boundingSphere = BoundingSphere(OneW<Float4>(), Half<Float>());

      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        boundingSphere.centerRadius = replaceX(boundingSphere.centerRadius, x(-boundingSphere.centerRadius));
        dummy += nearestIntersection(rayCasts[0], boundingSphere, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[1], boundingSphere, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[2], boundingSphere, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[3], boundingSphere, MaskAll<Size2::ValueType>());
      }
      return dummy;
    }

    [[nodiscard]] ARCH_NOINLINE Float
    benchmarkPlane(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations) noexcept
    {
      auto splittingPlane = SplittingPlane(oneW(Float4(static_cast<Float>(-0.1))), normalize3(zeroW(One<Float4>())));

      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        splittingPlane.normalDistance = replaceW(splittingPlane.normalDistance, w(-splittingPlane.normalDistance));
        dummy += nearestIntersection(rayCasts[0], splittingPlane, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[1], splittingPlane, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[2], splittingPlane, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(rayCasts[3], splittingPlane, MaskAll<Size2::ValueType>());
      }
      return dummy;
    }

    // The forms' closed-form tests, each varied per iteration (as the primitives above) so that nothing is hoisted
    [[nodiscard]] ARCH_NOINLINE Float benchmarkDisc(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
    {
      const DiscGeometry disc;
      auto casts = rayCasts;
      const auto mirrored = Float4(One<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>());
      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        for (auto& cast : casts)
        {
          cast.ray.origin = cast.ray.origin * mirrored;
        }
        dummy += nearestIntersection(casts[0], disc, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(casts[1], disc, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(casts[2], disc, MaskAll<Size2::ValueType>());
        dummy += nearestIntersection(casts[3], disc, MaskAll<Size2::ValueType>());
      }
      return dummy;
    }

    [[nodiscard]] ARCH_NOINLINE Float
    benchmarkCappedCone(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations) noexcept
    {
      CappedConeGeometry cone(One<Float>(), Half<Float>());
      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        cone.offsets = Float4(Zero<Float>(), static_cast<Float>(1.55), Zero<Float>(), Zero<Float>()) - cone.offsets;
        dummy += nearestIntersection(rayCasts[0], cone, MaskAll<Size2::ValueType>()).distance;
        dummy += nearestIntersection(rayCasts[1], cone, MaskAll<Size2::ValueType>()).distance;
        dummy += nearestIntersection(rayCasts[2], cone, MaskAll<Size2::ValueType>()).distance;
        dummy += nearestIntersection(rayCasts[3], cone, MaskAll<Size2::ValueType>()).distance;
      }
      return dummy;
    }

    [[nodiscard]] ARCH_NOINLINE Float
    benchmarkTruncatedPyramid(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations) noexcept
    {
      const TruncatedPyramidGeometry pyramid(
          Float2(One<Float>(), static_cast<Float>(0.8)), Float2(Half<Float>(), static_cast<Float>(0.4))
      );
      auto distances = pyramid.laneDistances;
      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        distances = Two<Float8>() - distances;
        dummy += convexPolyhedronIntersection(rayCasts[0], pyramid.laneNormals, distances, MaskAll<Size2::ValueType>())
                   .distance;
        dummy += convexPolyhedronIntersection(rayCasts[1], pyramid.laneNormals, distances, MaskAll<Size2::ValueType>())
                   .distance;
        dummy += convexPolyhedronIntersection(rayCasts[2], pyramid.laneNormals, distances, MaskAll<Size2::ValueType>())
                   .distance;
        dummy += convexPolyhedronIntersection(rayCasts[3], pyramid.laneNormals, distances, MaskAll<Size2::ValueType>())
                   .distance;
      }
      return dummy;
    }

    // Rays through a form's bounding box in all directions, evenly spread (the multiples of irrational numbers): as a
    // scene's tree tests them, unlike the few along the axes, which meet the flat and the symmetric parts
    [[nodiscard]] std::array<RayCast, 256> raysThrough(const AxisAlignedBoundingBox& bounding) noexcept
    {
      const auto spread = [](const ASizeT index, const Float offset)
      {
        const auto steps = Float4(
            static_cast<Float>(0.8191725), static_cast<Float>(0.6710436), static_cast<Float>(0.5497005), Zero<Float>()
        );
        const auto fractions = fract(multiplyAdd(steps, Float4(static_cast<Float>(index + 1)), Float4(offset)));
        return Two<Float4>() * fractions - One<Float4>();
      };
      std::array<RayCast, 256> rayCasts;
      for (auto i = Zero<ASizeT>(); i < rayCasts.size(); ++i)
      {
        const auto origin = oneW(Float4(static_cast<Float>(4)) * normalize3(spread(i, static_cast<Float>(0.17))));
        const auto middle = Half<Float4>() * (bounding.minimum + bounding.maximum);
        const auto target = multiplyAdd(Half<Float4>() * extents(bounding), spread(i, Half<Float>()), middle);
        rayCasts[i] = RayCast(
            Ray(origin, normalize3(zeroW(target - origin))), cullingOrientationToMask(-1), Zero<Size2>(),
            static_cast<Float>(1000)
        );
      }
      return rayCasts;
    }

    // A form's test by its geometry (primitives): the distance, whatever else its hit tells
    template <typename FormType>
    [[nodiscard]] Float
    geometryDistance(const RayCast& rayCast, const FormType& form, const Size2::ValueType originId) noexcept
    {
      const auto hit = nearestIntersection(rayCast, form.geometry, originId);
      if constexpr (requires { hit.distance; })
      {
        return hit.distance;
      }
      else
      {
        return hit;
      }
    }

    // A form's test by its geometry's free function, over the rays through its bounding box
    template <typename FormType>
    [[nodiscard]] ARCH_NOINLINE Float benchmarkForm(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
    {
      const FormType form{};
      const auto casts = raysThrough(form.getBounding());
      auto dummy = Zero<Float>();
      for (auto i = Zero<ASizeT>(); i < rayCasts.size() * iterations; ++i)
      {
        dummy += geometryDistance(casts[i % casts.size()], form, MaskAll<Size2::ValueType>());
      }
      return dummy;
    }

    // A form's test with its hit record (findNearestIntersection), over the rays through its bounding box
    [[nodiscard]] ARCH_NOINLINE Float benchmarkHits(const Form& form, const ASizeT iterations) noexcept
    {
      const auto casts = raysThrough(form.getBounding());
      FacetIntersection hit{};
      auto dummy = Zero<Float>();
      for (auto i = Zero<ASizeT>(); i < 4 * iterations; ++i)
      {
        dummy += form.findNearestIntersection(casts[i % casts.size()], nullptr, hit);
      }
      return dummy;
    }

    // A death star of two spheres in the node's own space, the second one with a transform of its own
    [[nodiscard]] std::unique_ptr<CSGNode> deathStar(const bool placed)
    {
        const auto center =
            Float4(static_cast<Float>(0.7), static_cast<Float>(0.3), static_cast<Float>(0.4), One<Float>());
        const auto radius = static_cast<Float>(0.6);
        TransformInfo transform;
        transform.translation = convert<Float3>(center);
        transform.scale = Float3(radius);
        return std::make_unique<CSGNode>(
            CSGOperation::Difference, CSGOperand(std::make_unique<Sphere>()),
            placed ? CSGOperand(std::make_unique<Sphere>(), transform)
                   : CSGOperand(std::make_unique<Sphere>(center, radius))
        );
    }

    // the sphere with its hit record over the death star's rays, against which the node's costs count
    [[nodiscard]] Float benchmarkSphereHits(const std::array<RayCast, 4>&, const ASizeT iterations)
    {
      return benchmarkHits(Sphere(), iterations);
    }

    [[nodiscard]] Float benchmarkDeathStar(const std::array<RayCast, 4>&, const ASizeT iterations)
    {
      return benchmarkHits(*deathStar(false), iterations);
    }

    [[nodiscard]] Float benchmarkPlacedDeathStar(const std::array<RayCast, 4>&, const ASizeT iterations)
    {
      return benchmarkHits(*deathStar(true), iterations);
    }

    // Lathes of one block of pieces (a cylinder: one piece; a hollow vase of 14 points: six) and of four (a vase of 34
    // points, its inside's points at other heights than its outside's)
    [[nodiscard]] std::vector<Float2> hollowVase()
    {
      std::vector<Float2> profile;
      for (const auto [radius, height] : {std::pair{0.0, -1.0}, {0.5, -1.0}, {0.6, -0.6}, {0.8, 0.0}, {0.5, 0.6},
                                          {0.3, 0.8}, {0.35, 1.0}, {0.3, 1.0}, {0.25, 0.8}, {0.45, 0.6}, {0.7, 0.0},
                                          {0.5, -0.6}, {0.4, -0.9}, {0.0, -0.9}})
      {
        profile.emplace_back(static_cast<Float>(radius), static_cast<Float>(height));
      }
      return profile;
    }

    [[nodiscard]] std::vector<Float2> fineVase()
    {
      std::vector<Float2> profile{Float2(Zero<Float>(), NegativeOne<Float>())};
      for (auto index = Zero<ASizeT>(); index < 16; ++index)
      {
        const auto height = -1.0 + 2.0 * static_cast<double>(index) / 15.0;
        profile.emplace_back(static_cast<Float>(0.55 + 0.25 * std::sin(3.0 * height)), static_cast<Float>(height));
      }
      for (auto index = Zero<ASizeT>(); index < 16; ++index)
      {
        const auto height = 1.0 - 1.9 * static_cast<double>(index) / 15.0;
        profile.emplace_back(static_cast<Float>(0.5 + 0.25 * std::sin(3.0 * height)), static_cast<Float>(height));
      }
      profile.emplace_back(Zero<Float>(), static_cast<Float>(-0.9));
      return profile;
    }

    [[nodiscard]] Float benchmarkLatheCylinder(const std::array<RayCast, 4>&, const ASizeT iterations)
    {
      return benchmarkHits(Lathe({Float2(One<Float>(), NegativeOne<Float>()), One<Float2>()}), iterations);
    }

    [[nodiscard]] Float benchmarkLatheVase(const std::array<RayCast, 4>&, const ASizeT iterations)
    {
      return benchmarkHits(Lathe(hollowVase()), iterations);
    }

    [[nodiscard]] Float benchmarkLatheFineVase(const std::array<RayCast, 4>&, const ASizeT iterations)
    {
      const Lathe lathe(fineVase());
      return benchmarkHits(lathe, iterations);
    }

    [[nodiscard]] ARCH_NOINLINE Float
    benchmarkMeshFacet(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
    {
      auto mesh = Mesh::buildTriangleMesh();
      auto f1 = FacetIntersection();
      auto f2 = FacetIntersection();

      auto dummy = Zero<Float>();
      for (auto i{VectorIndices::X}; i < iterations; ++i)
      {
        dummy += mesh->findNearestIntersection(rayCasts[0], &f1, f2);
        dummy += mesh->findNearestIntersection(rayCasts[1], &f1, f2);
        dummy += mesh->findNearestIntersection(rayCasts[2], &f1, f2);
        dummy += mesh->findNearestIntersection(rayCasts[3], &f1, f2);
      }

      return dummy;
    }
  }

  void runIntersectionBenchmarks(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto benchmarkSome = [&rayCasts](auto benchmarkFn, const std::string& name, const ASizeT runs)
    {
      const auto timeFactor = reciprocal(static_cast<Float_64>(4 * runs));
      Log.info([name] { return "Running: " + name; });
      const auto wallStart = std::chrono::steady_clock::now();
      const auto start = timeStamp();
      sink = sink + static_cast<double>(benchmarkFn(rayCasts, runs));
      const auto cycles = static_cast<Float_64>(timeStamp() - start) * timeFactor;
      const auto wallSeconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - wallStart).count();
      Log.info([name, cycles, wallSeconds]
      {
        return name + ": " + std::to_string(cycles) + " cycles/intersection (" + std::to_string(wallSeconds) + "s)";
      });
    };

    auto benchmark = [&benchmarkSome, iterations](auto benchmarkFn, const std::string& name)
    {
      benchmarkSome(benchmarkFn, name, iterations);
    };
    // these take up to 20 times as long as a box's
    auto benchmarkSlower = [&benchmarkSome, iterations](auto benchmarkFn, const std::string& name)
    {
      benchmarkSome(benchmarkFn, name, iterations / 8);
    };

    benchmark(benchmarkAABBOverlaps, "Ray-AABBx2 overlaps (traversal costs of kd-tree)");
    benchmark(benchmarkAABB, "Ray-AABB nearest intersection");
    benchmark(benchmarkSphere, "Ray-BoundingSphere nearest intersection");
    benchmark(benchmarkPlane, "Ray-SplittingPlane nearest intersection");
    benchmark(benchmarkDisc, "Ray-Disc nearest intersection");
    benchmark(benchmarkCappedCone, "Ray-CappedCone nearest intersection");
    benchmark(benchmarkTruncatedPyramid, "Ray-TruncatedPyramid nearest intersection");
    benchmarkSlower(benchmarkForm<RoundCone>, "Ray-RoundCone nearest intersection");
    benchmarkSlower(benchmarkForm<RoundBox>, "Ray-RoundBox nearest intersection");
    benchmarkSlower(benchmarkForm<RoundedCylinder>, "Ray-RoundedCylinder nearest intersection");
    benchmarkSlower(benchmarkForm<Torus>, "Ray-Torus nearest intersection");
    benchmarkSlower(benchmarkForm<CappedTorus>, "Ray-CappedTorus nearest intersection");
    benchmarkSlower(benchmarkForm<Link>, "Ray-Link nearest intersection");
    benchmarkSlower(benchmarkForm<HexagonalPrism>, "Ray-HexagonalPrism nearest intersection");
    benchmarkSlower(benchmarkForm<TriangularPrism>, "Ray-TriangularPrism nearest intersection");
    benchmarkSlower(benchmarkForm<Wedge>, "Ray-Wedge nearest intersection");
    benchmarkSlower(benchmarkForm<Octahedron>, "Ray-Octahedron nearest intersection");
    benchmarkSlower(benchmarkForm<QuarticSphere>, "Ray-QuarticSphere nearest intersection");
    benchmarkSlower(benchmarkForm<Goursat>, "Ray-Goursat nearest intersection");
    benchmark(benchmarkMeshFacet, "Ray-Triangle (Mesh Facet) nearest intersection");
    benchmarkSlower(benchmarkSphereHits, "Ray-Sphere nearest intersection with its record");
    benchmarkSlower(benchmarkDeathStar, "Ray-CSG death star (sphere - sphere) with its record");
    benchmarkSlower(benchmarkPlacedDeathStar, "Ray-CSG death star, the second sphere placed, with its record");
    benchmarkSlower(benchmarkLatheCylinder, "Ray-Lathe cylinder (1 block) with its record");
    benchmarkSlower(benchmarkLatheVase, "Ray-Lathe hollow vase (1 block) with its record");
    benchmarkSlower(benchmarkLatheFineVase, "Ray-Lathe fine vase (" + std::to_string(Lathe(fineVase()).getFaceCount())
                                                + " segments) with its record");
  }
}
