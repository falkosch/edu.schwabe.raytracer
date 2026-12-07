#pragma once

#include "primitives_tests.h"

#include <functional>

namespace primitives::test {
  // A geometry as the ray checks see it, whatever the signatures of its test, its normals and its crossings are
  struct GeometryProbe {
    // What a ray meets: the distance along it (the ray cast's reach where it misses) and the outward unit normal there
    struct Hit {
      Float distance;
      Float4 normal;
    };

    // How the normal at a hit compares with the gradient of the distance there
    enum class Gradient {
      // an exact distance or one that is exact beside the faces: the gradient is the normal, but at edges, where its
      // length isn't 1
      Unit,
      // a bound of a smooth surface: the gradient has the normal's direction
      Direction,
      // the geometry has no normals
      None
    };

    using Distance = std::function<Float(const Float4 &point)>;
    using Nearest = std::function<Hit(const RayCast &rayCast, Size2::ValueType originId)>;
    using Span = std::function<Float4(const Ray &ray)>;

    AxisAlignedBoundingBox bounds;

    // signedDistance
    Distance distance;

    // nearestIntersection, with normalAt at its point
    Nearest nearest;

    // crossings of a convex solid: where the ray's line enters it (x) and leaves it (y), x > y where it misses; empty
    // for the others
    Span span;

    Gradient gradient = Gradient::Unit;

    // The test gives a ray that starts inside the solid the entry behind its start, a negative distance, unless front
    // faces are culled (the sphere's, as the forms' tests have it): the checks leave those rays out
    bool entryBehindStart = false;
  };
}
