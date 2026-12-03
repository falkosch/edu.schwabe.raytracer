#include "intersection_benchmarks.h"

#include <chrono>
#include <intrin.h>
#include <logging.h>
#include <string>

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Wedge.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace primitives;
using namespace raytracer;

namespace benchmarks
{
  ARCH_NOINLINE bool benchmarkAABBOverlaps(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto boundingBox1 = AxisAlignedBoundingBox(Float4(-1.f, -1.f, -1.f, 1.f), Float4(2.f, 1.f, 1.f, 1.f));
    const auto boundingBox2 = AxisAlignedBoundingBox(Float4(-1.f, -1.f, 1.f, 1.f), Float4(1.f, 1.f, 2.f, 1.f));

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

  ARCH_NOINLINE Float benchmarkAABB(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto boundingBox = AxisAlignedBoundingBox(Float4(-1.f, -1.f, -1.f, 1.f), Float4(2.f, 1.f, 1.f, 1.f));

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

  ARCH_NOINLINE Float benchmarkSphere(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto boundingSphere = BoundingSphere(Float4(0.f, 0.f, 0.f, 1.f), 0.5f);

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

  ARCH_NOINLINE Float benchmarkPlane(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto splittingPlane = SplittingPlane(Float4(-0.1f, -0.1f, -0.1f, 1.0f), normalize3(Float4(1.f, 1.f, 1.f, 0.f)));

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
  ARCH_NOINLINE Float benchmarkDisc(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto casts = rayCasts;
    auto dummy = Zero<Float>();
    for (auto i{VectorIndices::X}; i < iterations; ++i)
    {
      casts[0].ray.origin = replaceY(casts[0].ray.origin, -y(casts[0].ray.origin));
      dummy += discIntersection(casts[0], MaskAll<Size2::ValueType>());
      dummy += discIntersection(casts[1], MaskAll<Size2::ValueType>());
      dummy += discIntersection(casts[2], MaskAll<Size2::ValueType>());
      dummy += discIntersection(casts[3], MaskAll<Size2::ValueType>());
    }
    return dummy;
  }

  ARCH_NOINLINE Float benchmarkCappedCone(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    CappedCone cone(1.f, 0.5f);
    auto dummy = Zero<Float>();
    for (auto i{VectorIndices::X}; i < iterations; ++i)
    {
      cone.offsets = Float4(0.f, 1.55f, 0.f, 0.f) - cone.offsets;
      dummy += cappedConeIntersection(rayCasts[0], cone, MaskAll<Size2::ValueType>()).distance;
      dummy += cappedConeIntersection(rayCasts[1], cone, MaskAll<Size2::ValueType>()).distance;
      dummy += cappedConeIntersection(rayCasts[2], cone, MaskAll<Size2::ValueType>()).distance;
      dummy += cappedConeIntersection(rayCasts[3], cone, MaskAll<Size2::ValueType>()).distance;
    }
    return dummy;
  }

  ARCH_NOINLINE Float benchmarkTruncatedPyramid(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    const TruncatedPyramid pyramid(Float2(1.f, 0.8f), Float2(0.5f, 0.4f));
    auto distances = pyramid.laneDistances;
    auto dummy = Zero<Float>();
    for (auto i{VectorIndices::X}; i < iterations; ++i)
    {
      distances = Float8(2.f) - distances;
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
  std::array<RayCast, 256> raysThrough(const AxisAlignedBoundingBox& bounding)
  {
    const auto spread = [](const ASizeT index, const Float offset)
    {
      const auto steps = Float4(0.8191725f, 0.6710436f, 0.5497005f, 0.f);
      const auto fractions = fract(multiplyAdd(steps, Float4(static_cast<Float>(index + 1)), Float4(offset)));
      return Float4(2.f) * fractions - One<Float4>();
    };
    std::array<RayCast, 256> rayCasts;
    for (auto i = Zero<ASizeT>(); i < rayCasts.size(); ++i)
    {
      const auto origin = oneW(Float4(4.f) * normalize3(spread(i, 0.17f)));
      const auto middle = Half<Float4>() * (bounding.minimum + bounding.maximum);
      const auto target = multiplyAdd(Half<Float4>() * extents(bounding), spread(i, Half<Float>()), middle);
      rayCasts[i] = RayCast(
        Ray(origin, normalize3(zeroW(target - origin))), cullingOrientationToMask(-1), Zero<Size2>(), 1000.f
      );
    }
    return rayCasts;
  }

  // A form's test by its free function, over the rays through its bounding box
  template <typename FormType, auto Intersection>
  ARCH_NOINLINE Float benchmarkForm(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    const FormType form{};
    const auto casts = raysThrough(form.getBounding());
    auto dummy = Zero<Float>();
    for (auto i = Zero<ASizeT>(); i < rayCasts.size() * iterations; ++i)
    {
      dummy += Intersection(casts[i % casts.size()], form, MaskAll<Size2::ValueType>());
    }
    return dummy;
  }

  Float slabSolidDistance(const RayCast& rayCast, const SlabSolid& solid, const Size2::ValueType originId)
  {
    return slabSolidIntersection(rayCast, solid, originId).distance;
  }

  Float quarticSphereDistance(const RayCast& rayCast, const QuarticSphere&, const Size2::ValueType originId)
  {
    return quarticSphereIntersection(rayCast, originId);
  }

  ARCH_NOINLINE Float benchmarkMeshFacet(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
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

  void runIntersectionBenchmarks(const std::array<RayCast, 4>& rayCasts, const ASizeT iterations)
  {
    auto benchmarkSome = [&rayCasts](auto benchmarkFn, const std::string& name, const ASizeT iterations)
    {
      const auto timeFactor = reciprocal(static_cast<Float_64>(4 * iterations));
      Log.info([name] { return "Running: " + name; });
      const auto wallStart = std::chrono::steady_clock::now();
      const auto start = __rdtsc();
      auto dummy = benchmarkFn(rayCasts, iterations);
      (void)dummy;
      const auto cycles = static_cast<Float_64>(__rdtsc() - start) * timeFactor;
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
    benchmarkSlower(benchmarkForm<RoundCone, roundConeIntersection>, "Ray-RoundCone nearest intersection");
    benchmarkSlower(benchmarkForm<RoundBox, roundBoxIntersection>, "Ray-RoundBox nearest intersection");
    benchmarkSlower(
        benchmarkForm<RoundedCylinder, roundedCylinderIntersection>, "Ray-RoundedCylinder nearest intersection"
    );
    benchmarkSlower(benchmarkForm<Torus, torusIntersection>, "Ray-Torus nearest intersection");
    benchmarkSlower(benchmarkForm<CappedTorus, cappedTorusIntersection>, "Ray-CappedTorus nearest intersection");
    benchmarkSlower(benchmarkForm<Link, linkIntersection>, "Ray-Link nearest intersection");
    benchmarkSlower(benchmarkForm<HexagonalPrism, slabSolidDistance>, "Ray-HexagonalPrism nearest intersection");
    benchmarkSlower(benchmarkForm<TriangularPrism, slabSolidDistance>, "Ray-TriangularPrism nearest intersection");
    benchmarkSlower(benchmarkForm<Wedge, slabSolidDistance>, "Ray-Wedge nearest intersection");
    benchmarkSlower(benchmarkForm<Octahedron, slabSolidDistance>, "Ray-Octahedron nearest intersection");
    benchmarkSlower(benchmarkForm<QuarticSphere, quarticSphereDistance>, "Ray-QuarticSphere nearest intersection");
    benchmarkSlower(benchmarkForm<Goursat, goursatIntersection>, "Ray-Goursat nearest intersection");
    benchmark(benchmarkMeshFacet, "Ray-Triangle (Mesh Facet) nearest intersection");
  }
}
