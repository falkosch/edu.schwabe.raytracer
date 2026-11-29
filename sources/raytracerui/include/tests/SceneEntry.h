#pragma once

#include <scenemodel.h>

namespace raytracerui {
  // A selectable scene: its command-line id (--scene=<id>), its label in the scene dropdown, and its scene file in data/
  // (data/scenes/scene.schema.json describes them) or, for a scene built in code, the function that builds it
  struct SceneEntry {
    const char *id;
    const char *label;
    const char *file;
    scenemodel::SceneModel (*generate)();
  };
}
