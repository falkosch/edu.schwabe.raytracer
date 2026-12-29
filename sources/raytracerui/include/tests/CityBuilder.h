#pragma once

#include "CityPlan.h"

#include <raytracing/common/SeededRandom.h>
#include <scenemodel.h>
#include <vectorization.h>

#include <array>
#include <string>

namespace raytracerui {
  using namespace vectorization;
  using raytracer::SeededRandom;

  // Builds a city at night on the plan of its seed (CityPlan) by a small grammar. A building on a lot is by its height
  // a house (a hipped roof), flats (two bodies through each other) or a tower (tiers, each smaller than the one below,
  // a crown of light, a mast with a beacon), all with windows of which some are lit; tanks and coolers stand on flat
  // roofs. Around them pavements, grass and trees, street lamps, cars and signs. Each part takes random numbers of its
  // own, so that a change of one leaves the others as they are
  class CityBuilder {
  public:
    // The scene to add the city to
    CityBuilder(scenemodel::SceneModel& scene, UInt_32 seed);

    void build();

  private:
    using Color = scenemodel::Color;
    using FormKind = scenemodel::FormKind;
    using MaterialModel = scenemodel::MaterialModel;
    using ObjectModel = scenemodel::ObjectModel;

    scenemodel::SceneModel& scene;
    CityPlan plan;
    SeededRandom random;

    // Where the city is high, and how high per the highest
    struct Center {
      Float2 position;
      Float height;
    };

    std::array<Center, 4> centers;

    MaterialModel roof;
    MaterialModel steel;
    MaterialModel beacon;

    // How high the city is at a place, from 0 to 1
    [[nodiscard]] Float centralityAt(const Float2& position) const noexcept;

    ObjectModel& add(
        std::string name, FormKind kind, const Float3& middle, const Float3& halfSize, const MaterialModel& material
    );

    // An object that stands on the height bottom
    ObjectModel& stand(
        std::string name, FormKind kind, const Float2& at, Float bottom, const Float2& halfSize, Float height,
        const MaterialModel& material
    );

    // A point light
    void light(std::string name, const Float3& position, const Color& color, Float brightness);

    void layGround();

    void raiseBuilding(const CityPlan::Area& lot, const std::string& number, SeededRandom numbers);

    void raiseHouse(
        const CityPlan::Area& lot, const std::string& number, int floors, const Color& color, SeededRandom& numbers
    );

    void raiseFlats(
        const Float2& at, const Float2& halfSize, const std::string& number, int floors, const Color& color,
        SeededRandom& numbers
    );

    void raiseTower(
        const Float2& at, const Float2& lotHalfSize, const std::string& number, int floors, const Color& color,
        SeededRandom& numbers
    );

    // A box or a cylinder with windows all around, and the roof on it
    void raiseStorey(
        const std::string& name, FormKind kind, const Float2& at, Float bottom, const Float2& halfSize, int floors,
        const MaterialModel& walls, bool offices, SeededRandom& numbers
    );

    // Coolers, and on some roofs a water tank
    void furnishRoof(
        const Float2& at, const Float2& halfSize, Float bottom, const std::string& name, SeededRandom& numbers
    );

    // Dashes along the middle of the wider streets
    void paintRoads();

    void plantTrees();

    void putUpLamps();

    void driveCars();

    void driveCar(
        const std::string& name, const Float2& at, const Float2& direction, SeededRandom& numbers,
        const MaterialModel& headlight, const MaterialModel& taillight
    );

    // Upright signs on some of the walls along the streets, each with a light of its colour
    void hangSigns();

    [[nodiscard]] bool facesStreet(const CityPlan::Area& lot, const Float2& direction) const noexcept;
  };
}
