#pragma once

#include <scenemodel.h>

namespace raytracerui {
  // A city at night that the seed generates (CityPlan): towers with setbacks, slabs of flats and houses, their windows
  // lit here and there, tanks and masts on their roofs, parks with trees, cars, and a street lamp every few steps, each
  // a point light: about 10000 objects and 600 lights. Built in code rather than in a scene file, for its size.
  [[nodiscard]] scenemodel::SceneModel proceduralScene(UInt_32 seed);

  // The catalog's: the city of the seed its camera was placed for
  [[nodiscard]] scenemodel::SceneModel proceduralScene();
}
