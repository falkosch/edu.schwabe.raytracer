#pragma once

#include <scenemodel/FormModel.h>

#include <string>

namespace raytracerui
{
    // The form as the UI names it: its kind with what tells it apart (a box's mapping, a mesh's file, a CSG form's
    // operation and operands)
    [[nodiscard]] std::string formName(const scenemodel::FormModel& form);
}
