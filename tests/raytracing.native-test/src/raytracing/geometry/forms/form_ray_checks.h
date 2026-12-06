#pragma once

#include "raytracing_tests.h"

#include <functional>

namespace raytracer::test {
  // The ray casts and checks that the forms' tests share

  // Sees the front and the back faces
  RayCast rayCast(const Float4 &origin, const Float4 &direction, Float maxDistance = static_cast<Float>(100));

  // Culls the back faces (orientation -1) or the front faces (1), as primary rays and rays inside a transmissive object
  // do
  RayCast culledRayCast(const Float4 &origin, const Float4 &direction, Int orientation);

  // Starts on the form itself, at a point of its surface; orientation 0 sees both faces
  RayCast rayCastFrom(const Form &form, const Float4 &point, const Float4 &direction, Int orientation = 0);

  // Starts where the ray before hit, on the form there (the intersection's node: a CSG node's operand's form)
  RayCast rayCastFromHit(const FacetIntersection &hit, const Float4 &direction, Int orientation = 0);

  // The distance of the nearest intersection, the ray cast's reach where there is none
  Float nearestDistance(const Form &form, const RayCast &rayCast);

  // The nearest intersection, which the ray cast must have with the form
  FacetIntersection nearestHit(const Form &form, const RayCast &rayCast);

  void assertDirection(const Float4 &expected, const Float4 &actual, const wchar_t *message);

  // The first bound of the form's spans that the ray sees (an entry ahead unless front faces are culled, an exit ahead
  // unless back faces are), as a CSG node takes it, the ray cast's reach where there is none; checks that the spans
  // are in order and apart
  Float firstSeenSpanBound(const Form &form, const RayCast &rayCast);

  // Compares the form with a reference, the signed distance from its surface (negative inside) in double precision:
  // some hundred rays through its bounding box, from outside and inside it, of three lengths, with either face culled
  // and none, and from where they hit it on in other directions. The reference steps along each ray by that distance
  // and gives the crossings, of which the form must find the first seen one. Also its normals against the distance's
  // gradient and its texture coordinates' range. A solid's spans must give the same as its nearest intersections.
  void
  assertMatchesSignedDistance(const Form &form, const std::function<double(double x, double y, double z)> &distance);
}
