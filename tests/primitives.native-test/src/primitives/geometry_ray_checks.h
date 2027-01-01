#pragma once

#include "primitives_tests.h"

#include "GeometryProbe.h"

namespace primitives::test {
  // The ray casts and checks that the geometries' tests share

  // The id of the geometry a ray starts on (rayCastFrom), for the tests' originId
  constexpr Size2::ValueType OwnId = 1;

  // Sees the front and the back faces (orientation 0), or culls the back faces (-1) or the front faces (1), as primary
  // rays and rays inside a transmissive object do
  RayCast rayCast(const Float4 &origin, const Float4 &direction, Int orientation = 0);

  // Starts on the geometry itself (OwnId), at a point of its surface
  RayCast rayCastFrom(const Float4 &point, const Float4 &direction, Int orientation = 0);

  // A point (w 1)
  Float4 at(double x, double y, double z);

  // A ray and its reverse from the same origin are inside the geometry along the same part of their line, or both
  // nowhere (`spanOf`: the entry in x, the exit in y, none where x > y)
  void assertSameSpanBothWays(
      const GeometryProbe::Span &spanOf, const Float4 &origin, const Float4 &direction, const wchar_t *message
  );

  // A distance at a known point, within the rounding of distances of the size 1
  void assertDistance(Float expected, Float actual, const wchar_t *message);

  // The gradient of an exact distance has the length 1, within the rounding of its central differences
  void assertUnitGradient(const GeometryProbe::Distance &distance, const Float4 &point, const wchar_t *message);

  // The gradient of the distance at a point by central differences, w 0: of length 1 for an exact distance, but where
  // the nearest point of the surface isn't the only one
  Float4 gradientAt(const GeometryProbe::Distance &distance, const Float4 &point);

  // No two points' distances differ by more than the points are apart, as an exact distance's and a bound's don't:
  // pairs of points in and around the bounds
  void assertNeverSteeperThanOne(const GeometryProbe &probe);

  // Compares the geometry's test with its signed distance (negative inside; a bound that is 0 on the surface only
  // serves as well): some hundred rays through its bounding box, from outside and inside it, of three lengths, with
  // either face culled and none, and from where they hit it on in other directions. Stepping along each ray by the
  // distance gives its crossings, of which the test must find the first seen one. Also the normals against the
  // distance's gradient, and a convex solid's span against the crossings of the ray's line.
  //
  // The distance is the API's, in its precision: the rays' points are taken in double precision and rounded for it,
  // and the offsets and tolerances that its rounding sets (the gradient's) follow the precision's epsilon.
  void assertMatchesSignedDistance(const GeometryProbe &probe);
}
