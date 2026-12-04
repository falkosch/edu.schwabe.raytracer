#include "raytracing_tests.h"

namespace raytracer::test {
  TEST_CLASS(BoxTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const Box box{};
      const auto bounding = box.getBounding();
      Assert::AreEqual(NegativeOne<Float>(), x(bounding.minimum), L"default min x", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), y(bounding.minimum), L"default min y", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), z(bounding.minimum), L"default min z", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(bounding.maximum), L"default max x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(bounding.maximum), L"default max y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(bounding.maximum), L"default max z", LINE_INFO());
    }

    TEST_METHOD(constructsFromMinMax) {
      const Box box{
          Float4{NegativeTwo<Float>(), static_cast<Float>(-3), static_cast<Float>(-4), Zero<Float>()},
          Float4{Two<Float>(), static_cast<Float>(3), static_cast<Float>(4), Zero<Float>()}
      };
      const auto bounding = box.getBounding();
      Assert::AreEqual(NegativeTwo<Float>(), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), z(bounding.maximum), L"max z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionHitsZFace) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"should hit -z face at distance 4", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionHitsXFace) {
      const Box box{};
      const Ray ray{
          Float4{static_cast<Float>(5), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"should hit +x face at distance 4", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionHitsYFace) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), static_cast<Float>(-5), Zero<Float>(), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"should hit -y face at distance 4", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionMisses) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"miss should return maxDistance", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionMissesDiagonally) {
      const Box box{};
      const auto dir = normalize3(Float4{Zero<Float>(), static_cast<Float>(1.01), One<Float>(), Zero<Float>()});
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, dir};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"ray angled above box should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBeyondMaxDistance) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(3)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(3), distance, L"hit beyond maxDistance should return maxDistance", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionRayBehindBox) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"box behind ray should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionFromInsideFrontfaceCulled) {
      const Box box{};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const auto culling = blend<false, true, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(One<Float>(), distance, L"frontface culled should return backface exit at z=1", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNormalZFace) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.surfaceNormal), L"normal y", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), z(intersection.surfaceNormal), L"normal z should face -z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNormalXFace) {
      const Box box{};
      const Ray ray{
          Float4{static_cast<Float>(5), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(One<Float>(), x(intersection.surfaceNormal), L"normal x should face +x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.surfaceNormal), L"normal y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(intersection.surfaceNormal), L"normal z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsVertex) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.vertex), L"vertex x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.vertex), L"vertex y", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), z(intersection.vertex), L"vertex z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNode) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::IsTrue(intersection.node == &box, L"node should point to box", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionOffCenter) {
      const Box box{zeroW(Two<Float4>()), zeroW(Float4(static_cast<Float>(4)))};
      const Ray ray{
          Float4{static_cast<Float>(3), static_cast<Float>(3), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(7), distance, L"should hit -z face at distance 7", LINE_INFO());
    }

    TEST_METHOD(findAnyIntersectionHits) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findAnyIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"findAny should match findNearest", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionDiagonal) {
      const Box box{};
      const auto dir = normalize3(zeroW(One<Float4>()));
      const Ray ray{zeroW(Float4(static_cast<Float>(-5))), dir};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);
      const Float expected = static_cast<Float>(4) * std::sqrt(static_cast<Float>(3));

      Assert::AreEqual(expected, distance, static_cast<Float>(0.001), L"diagonal distance to corner", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionEdgeHit) {
      const Box box{};
      const Ray ray{Float4{One<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(4), distance, L"hitting box edge along z should still intersect", LINE_INFO()
      );
      Assert::AreEqual(NegativeOne<Float>(), z(intersection.vertex), L"vertex z should be on -z face", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(intersection.vertex), L"vertex x should be on edge", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNormalPositiveZFace) {
      const Box box{};
      const Ray ray{
          Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(5), Zero<Float>()},
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.surfaceNormal), L"normal y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(intersection.surfaceNormal), L"normal z should face +z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNormalNegativeXFace) {
      const Box box{};
      const Ray ray{Float4{static_cast<Float>(-5), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(NegativeOne<Float>(), x(intersection.surfaceNormal), L"normal x should face -x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.surfaceNormal), L"normal y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(intersection.surfaceNormal), L"normal z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNormalPositiveYFace) {
      const Box box{};
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(5), Zero<Float>(), Zero<Float>()},
          Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(intersection.surfaceNormal), L"normal y should face +y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(intersection.surfaceNormal), L"normal z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNormalNegativeYFace) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), static_cast<Float>(-5), Zero<Float>(), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), y(intersection.surfaceNormal), L"normal y should face -y", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(intersection.surfaceNormal), L"normal z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBackfaceCulled) {
      const Box box{};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const auto culling = blend<false, true, false, false>(MaskAll<Float4::VectorBoolType>(), Zero<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(100), distance, L"backface culled from inside should miss both hits", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionAtExactMaxDistance) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(4)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"t == maxDistance is out of reach", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsTexCoords) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::IsTrue(
          x(intersection.texCoords) >= Zero<Float>() && x(intersection.texCoords) <= One<Float>(),
          L"texCoord u in [0,1]", LINE_INFO()
      );
      Assert::IsTrue(
          y(intersection.texCoords) >= Zero<Float>() && y(intersection.texCoords) <= One<Float>(),
          L"texCoord v in [0,1]", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), w(intersection.texCoords), L"texCoord w should be 1", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTexCoordsVaryWithHitPosition) {
      const Box box{BoxTextureMapping::Spherical};
      const RayCast rayCastZ{
          Ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()},
          Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
      };
      const RayCast rayCastX{
          Ray{Float4{static_cast<Float>(5), Zero<Float>(), Zero<Float>(), Zero<Float>()},
              Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}},
          Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
      };
      FacetIntersection intersectionZ{}, intersectionX{};

      box.findNearestIntersection(rayCastZ, nullptr, intersectionZ);
      box.findNearestIntersection(rayCastX, nullptr, intersectionX);

      Assert::AreNotEqual(x(intersectionZ.texCoords), x(intersectionX.texCoords), L"u should differ for different faces", LINE_INFO());
    }

    static Float4 texCoordsOfHit(const Box &box, const Float4 &origin, const Float4 &direction) {
      const RayCast rayCast{
          Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
      };
      FacetIntersection intersection{};
      box.findNearestIntersection(rayCast, nullptr, intersection);
      return intersection.texCoords;
    }

    TEST_METHOD(perFaceTexCoordsAreUprightOnEachFace) {
      // the default box spans [-1, 1]^3, so a face coordinate is (position + 1) / 2
      const Box box{};
      const auto front = texCoordsOfHit(
          box, Float4{Half<Float>(), -Half<Float>(), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), x(front), static_cast<Float>(1e-5), L"-z face: u grows towards -x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), y(front), static_cast<Float>(1e-5), L"-z face: v grows towards +y", LINE_INFO()
      );
      const auto back = texCoordsOfHit(
          box, Float4{Half<Float>(), -Half<Float>(), static_cast<Float>(5), One<Float>()},
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), x(back), static_cast<Float>(1e-5), L"+z face: u grows towards +x", LINE_INFO()
      );
      const auto side = texCoordsOfHit(
          box, Float4{static_cast<Float>(5), Half<Float>(), Half<Float>(), One<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), x(side), static_cast<Float>(1e-5), L"+x face: u grows towards -z", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), y(side), static_cast<Float>(1e-5), L"+x face: v grows towards +y", LINE_INFO()
      );
      const auto top = texCoordsOfHit(
          box, Float4{Half<Float>(), static_cast<Float>(5), -Half<Float>(), One<Float>()},
          Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), x(top), static_cast<Float>(1e-5), L"top face: u grows towards +x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), y(top), static_cast<Float>(1e-5), L"top face: v grows towards -z", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), w(top), L"homogeneous w", LINE_INFO());
    }

    TEST_METHOD(longBoxHitNearItsEndKeepsTheTopFace) {
      const Box box{
          Float4{NegativeTwo<Float>(), -Half<Float>(), -Half<Float>(), One<Float>()},
          Float4{Two<Float>(), Half<Float>(), Half<Float>(), One<Float>()}
      };
      const RayCast rayCast{
          Ray{Float4{static_cast<Float>(1.8), static_cast<Float>(5), Zero<Float>(), One<Float>()},
              Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}},
          Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
      };
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(intersection.surfaceNormal), L"normal y of the top face", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.95), x(intersection.texCoords), static_cast<Float>(1e-5), L"u along the box's length",
          LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionOnSurfaceWithSelfOcclusion) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, OneZ<Float4>()};
      const auto originId = reinterpret_cast<ASizeT>(&box);
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, originId), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Two<Float>(), distance, L"self-occlusion skips near face, returns far face at z=1", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSmoothedNormalMatchesSurfaceNormal) {
      const Box box{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      box.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.smoothedNormal), L"smoothed should match surface on box", LINE_INFO());
    }
  };
}
