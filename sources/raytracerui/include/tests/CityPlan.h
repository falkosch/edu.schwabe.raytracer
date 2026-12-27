#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracerui {
  using namespace vectorization;

  // The ground plan of a generated city: a square cut into blocks by streets, wide ones first, some blocks parks, the
  // others lots for a building each; the lamps along the streets and the trees in the parks. x to the right, z towards
  // the viewer; a unit is about 25 m
  struct CityPlan {
    struct Area {
      Float2 least;
      Float2 most;

      [[nodiscard]] Float2 size() const noexcept;
      [[nodiscard]] Float2 middle() const noexcept;
      [[nodiscard]] bool contains(const Float2& point) const noexcept;
      // Smaller by the margin on every side
      [[nodiscard]] Area inset(Float margin) const noexcept;
    };

    struct Street {
      Area area;
      // Whether it runs along x, else along z
      bool alongX;
      // How often the city had been cut before: 0 the main avenue, along z through the middle
      int level;
    };

    struct Lamp {
      Float2 position;
      // Towards the middle of its street
      Float2 towardsStreet;
      int level;
    };

    struct Tree {
      Float2 position;
      // The distance to the nearest other tree is at least the sum of both
      Float radius;
    };

    std::vector<Street> streets;
    std::vector<Area> blocks;
    std::vector<Area> lots;
    std::vector<Area> parks;
    std::vector<Lamp> lamps;
    std::vector<Tree> trees;

    // How far the city reaches from its middle
    static constexpr auto HalfSize = static_cast<Float>(17);
    static constexpr auto SidewalkWidth = static_cast<Float>(0.16);

    [[nodiscard]] static CityPlan of(UInt_32 seed);
  };
}
