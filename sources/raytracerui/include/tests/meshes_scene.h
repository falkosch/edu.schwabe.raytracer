#pragma once

#include <scenemodel.h>

namespace raytracerui {
  // Every mesh in data/meshes in a grid, each scaled to the same size by its largest extent and turned upright, in
  // a light clay material in front of a dark backdrop. Loading all of them takes a few seconds. Built in code, as a
  // grid of the meshes.
  [[nodiscard]] scenemodel::SceneModel meshesScene();
}
