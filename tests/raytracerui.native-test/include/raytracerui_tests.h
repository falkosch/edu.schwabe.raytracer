#pragma once

#include <CppUnitTest.h>
using namespace Microsoft::VisualStudio::CppUnitTestFramework;

#include <SceneExplorer.h>
#include <SceneSession.h>
#include <tests/SceneCatalog.h>

#include <raytracing.h>
#include <scenemodel.h>
using namespace vectorization;
using namespace raytracerui;
using namespace scenemodel;

#include <filesystem>

namespace raytracerui::test
{
    // The test executor sets the working directory before each test: the scenes, meshes and textures load from data/,
    // as for the app (a helper, not TEST_METHOD_INITIALIZE, whose metadata clang warns about)
    inline void enterDataDirectory()
    {
        std::filesystem::current_path(DATA_DIRECTORY);
    }
}
