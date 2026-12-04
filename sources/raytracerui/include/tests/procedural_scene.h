#pragma once

#include <scenemodel.h>

namespace raytracerui {
  // A parametric grid: 7 x 7 x 7 point lights around 20 x 20 x 20 marble spheres and boxes, turned by their place.
  // Built in code rather than in a scene file, for its size.
  [[nodiscard]] scenemodel::SceneModel proceduralScene();
}
