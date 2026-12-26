#pragma once

namespace raytracerui
{
    // The scene dropdown: sceneCatalog()'s labels under their groups' headings (which can't be picked), index the shown
    // one (none for an index outside of the catalog: a scene file). True where another scene was picked: index is that.
    [[nodiscard]] bool sceneCombo(const char* label, int& index);
}
