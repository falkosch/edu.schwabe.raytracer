#pragma once

#include <scenemodel.h>

namespace raytracerui {
  // A selectable scene: the group of related scenes it is listed with, its command-line id (--scene=<id>), its label in
  // the scene dropdown, and its scene file in data/
  // (data/scenes/scene.schema.json describes them) or, for a scene built in code, the function that builds it
  struct SceneEntry {
    const char *group;
    const char *id;
    const char *label;
    const char *file;
    scenemodel::SceneModel (*generate)();
  };
}
