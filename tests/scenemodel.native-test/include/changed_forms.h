#pragma once

#include <scenemodel.h>

#include <vector>

namespace scenemodel::test
{
    // Each analytic form twice: with its kind's proportions, and with every parameter it has changed
    std::vector<FormModel> plainAndChangedForms();
}
