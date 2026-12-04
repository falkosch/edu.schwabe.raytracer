#pragma once

#include <CppUnitTest.h>
using namespace Microsoft::VisualStudio::CppUnitTestFramework;
#include <mixed_precision_assert.h>

// Dear ImGui Test Engine, before the using directives below: imgui_internal.h calls pow, log and sqrt, which
// vectorization overloads
#include <imgui_te_context.h>
#include <imgui_te_engine.h>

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
    // Assert also of float literals and Floats in the high-precision build
    using Assert = test_support::Assert;
}

namespace raytracerui::test
{
    // The test executor sets the working directory before each test: the scenes, meshes and textures load from data/,
    // as for the app (a helper, not TEST_METHOD_INITIALIZE, whose metadata clang warns about)
    inline void enterDataDirectory()
    {
        std::filesystem::current_path(DATA_DIRECTORY);
    }
}
