#include "scenemodel_tests.h"

#include <scenemodel/landscape_compilation.h>
#include <scenemodel/orientation_of.h>

#include <cmath>

namespace scenemodel::test
{
    namespace
    {
        [[nodiscard]] Float2 at(const double x, const double z)
        {
            return Float2(static_cast<Float>(x), static_cast<Float>(z));
        }

        void assertPoint(const Float2& expected, const Float2& actual, const wchar_t* const message)
        {
            Assert::IsTrue(length(expected - actual) < static_cast<Float>(1e-5), message, LINE_INFO());
        }

        [[nodiscard]] raytracer::LevelClearing compiled(const ClearingModel& clearing,
                                                        const FootprintLookup& footprints = {})
        {
            LandscapeModel model;
            model.clearings = {clearing};
            return compileLandscape(model, footprints).clearings.at(0);
        }
    }

    TEST_CLASS (LandscapeCompilationTest)
    {
        public
        :
        TEST_METHOD(handsItsParametersOn)
        {
            LandscapeModel model;
            model.seed = 5;
            model.size = at(3, 4);
            model.height = static_cast<Float>(7);
            model.featureSize = static_cast<Float>(8);
            model.roughness = static_cast<Float>(0.3);
            model.ridges = static_cast<Float>(0.2);
            model.warp = static_cast<Float>(0.4);
            model.edge = static_cast<Float>(0.6);
            model.erosion = static_cast<Float>(2);
            model.steepest = static_cast<Float>(33);
            model.depth = static_cast<Float>(0.7);
            model.resolution = 99;
            raytracer::LandscapeParameters expected;
            expected.seed = 5;
            expected.size = model.size;
            expected.height = model.height;
            expected.featureSize = model.featureSize;
            expected.roughness = model.roughness;
            expected.ridges = model.ridges;
            expected.warp = model.warp;
            expected.edge = model.edge;
            expected.erosion = model.erosion;
            expected.steepest = model.steepest;
            expected.depth = model.depth;
            expected.resolution = 99;
            Assert::IsTrue(expected == compileLandscape(model), L"all of them", LINE_INFO());
            Assert::IsTrue(
                raytracer::LandscapeParameters{} == compileLandscape(LandscapeModel{}), L"the same defaults",
                LINE_INFO()
            );
        }

        TEST_METHOD(rectanglesTurnAsObjectsDo)
        {
            ClearingModel clearing;
            clearing.position = at(1, 2);
            clearing.size = at(4, 2);
            clearing.rotation = static_cast<Float>(90);
            clearing.margin = static_cast<Float>(0.1);
            clearing.height = static_cast<Float>(3);
            const auto level = compiled(clearing);
            Assert::AreEqual(ASizeT{4}, level.outline.size(), L"corners", LINE_INFO());
            // the corner (-2, -1): x goes to -z, z to x
            assertPoint(at(0, 4), level.outline[0], L"the first corner");
            assertPoint(at(2, 0), level.outline[2], L"the one across");
            const auto turned = orientationOf(Float3(Zero<Float>(), clearing.rotation, Zero<Float>()))
                * Float4(static_cast<Float>(-2), Zero<Float>(), NegativeOne<Float>(), Zero<Float>());
            assertPoint(clearing.position + Float2(x(turned), z(turned)), level.outline[0], L"as an object");
            Assert::AreEqual(static_cast<Float>(0.1), level.margin, L"margin", LINE_INFO());
            Assert::AreEqual(Half<Float>(), level.blend, L"blend", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3), level.height.value(), L"height", LINE_INFO());
        }

        TEST_METHOD(discsLieWithinTheirOutline)
        {
            ClearingModel clearing;
            clearing.shape = ClearingShape::Disc;
            clearing.position = at(-1, 3);
            clearing.radius = Two<Float>();
            const auto level = compiled(clearing);
            for (auto corner = Zero<ASizeT>(); corner < level.outline.size(); ++corner)
            {
                const auto middle = Half<Float2>()
                    * (level.outline[corner] + level.outline[(corner + One<ASizeT>()) % level.outline.size()]);
                Assert::AreEqual(
                    Two<Float>(), length(middle - clearing.position), static_cast<Float>(1e-5), L"an edge touches it",
                    LINE_INFO()
                );
            }
            Assert::IsFalse(level.height.has_value(), L"the mean of its ground", LINE_INFO());
        }

        TEST_METHOD(objectsAreClearedByTheirHull)
        {
            ClearingModel clearing;
            clearing.shape = ClearingShape::Objects;
            clearing.objects = {"house", "shed", "no such"};
            const FootprintLookup footprints = [](const std::string& name)
            {
                ObjectsFootprint footprint;
                auto& box = footprint.corners;
                const auto offset = name == "shed" ? 3.0 : 0.0;
                for (auto corner = 0; corner < 8 && name != "no such"; ++corner)
                {
                    box.emplace_back(
                        static_cast<Float>(offset + ((corner & 1) != 0 ? 1.0 : -1.0)),
                        static_cast<Float>((corner & 2) != 0 ? 2.0 : 0.5 - offset),
                        static_cast<Float>((corner & 4) != 0 ? 1.0 : -1.0), One<Float>()
                    );
                }
                // the tree stands on the ground, wherever that is
                if (name == "house" || name == "shed")
                {
                    footprint.lowest = static_cast<Float>(0.5 - offset);
                }
                return footprint;
            };
            const auto level = compiled(clearing, footprints);
            Assert::AreEqual(ASizeT{4}, level.outline.size(), L"one rectangle around both", LINE_INFO());
            assertPoint(at(-1, -1), level.outline[0], L"left back");
            assertPoint(at(4, -1), level.outline[1], L"right back");
            assertPoint(at(4, 1), level.outline[2], L"right front");
            assertPoint(at(-1, 1), level.outline[3], L"left front");
            Assert::AreEqual(static_cast<Float>(-2.5), level.height.value(), L"under the lowest", LINE_INFO());

            clearing.height = One<Float>();
            Assert::AreEqual(One<Float>(), compiled(clearing, footprints).height.value(), L"the given one",
                             LINE_INFO());

            clearing.height.reset();
            clearing.objects = {"tree", "house"};
            Assert::AreEqual(
                Half<Float>(), compiled(clearing, footprints).height.value(), L"under the house alone", LINE_INFO()
            );
            clearing.objects = {"tree"};
            const auto ground = compiled(clearing, footprints);
            Assert::AreEqual(ASizeT{4}, ground.outline.size(), L"around the tree", LINE_INFO());
            Assert::IsFalse(ground.height.has_value(), L"the mean of the ground there", LINE_INFO());

            clearing.objects = {"no such"};
            Assert::IsTrue(compiled(clearing, footprints).outline.empty(), L"nothing to clear", LINE_INFO());
            Assert::IsTrue(compiled(clearing).outline.empty(), L"no scene", LINE_INFO());
        }

        TEST_METHOD(cutsAreSolidsAndTheBoxAroundObjects)
        {
            LandscapeModel model;
            LandscapeCutModel ball;
            ball.solid.count = {3, 1, 1};
            LandscapeCutModel cellar;
            cellar.shape = CutShape::Objects;
            cellar.objects = {"house", "no such"};
            cellar.margin = static_cast<Float>(0.1);
            cellar.solid.material = MaterialModel{};
            LandscapeCutModel nothing;
            nothing.shape = CutShape::Objects;
            nothing.objects = {"no such"};
            model.cuts = {ball, nothing, cellar};
            for (const auto degrees : {0, 20, 45, 100, -70})
            {
                // a house of 4 x 1 x 2 around (3, 1, -2), turned
                const auto turn = orientationOf(Float3(Zero<Float>(), static_cast<Float>(degrees), Zero<Float>()));
                const auto middle = Float4(static_cast<Float>(3), One<Float>(), static_cast<Float>(-2), Zero<Float>());
                const auto cuts = landscapeCuts(model, [&](const std::string& name)
                {
                    ObjectsFootprint footprint;
                    for (auto corner = 0; corner < 8 && name == "house"; ++corner)
                    {
                        footprint.corners.push_back(middle + turn * Float4(
                            static_cast<Float>((corner & 1) != 0 ? 2 : -2),
                            static_cast<Float>((corner & 2) != 0 ? 0.5 : -0.5),
                            static_cast<Float>((corner & 4) != 0 ? 1 : -1), Zero<Float>()
                        ));
                    }
                    return footprint;
                });
                Assert::AreEqual(ASizeT{2}, cuts.size(), L"the ball and the cellar", LINE_INFO());
                Assert::IsTrue(cuts[0] == ball.solid, L"the solid as it is", LINE_INFO());
                const auto& box = cuts[1];
                Assert::IsTrue(box.form == FormModel::of(FormKind::Box) && box.material.has_value(), L"a box",
                               LINE_INFO());
                Assert::AreEqual(static_cast<Float>(0.6), y(box.placement.scale), static_cast<Float>(1e-4), L"height",
                                 LINE_INFO());
                // its corners are the house's, 0.1 further out along each of its sides
                const auto toBox = inverse(orientationOf(box.placement.rotation));
                const auto center = convert<Float4>(box.placement.translation);
                auto touching = 0;
                for (auto corner = 0; corner < 8; ++corner)
                {
                    const auto grown = middle + turn * Float4(
                        static_cast<Float>((corner & 1) != 0 ? 2.1 : -2.1),
                        static_cast<Float>((corner & 2) != 0 ? 0.6 : -0.6),
                        static_cast<Float>((corner & 4) != 0 ? 1.1 : -1.1), Zero<Float>()
                    );
                    const auto at = abs(toBox * zeroW(grown - center)) / convert<Float4>(box.placement.scale);
                    touching += std::abs(x(at) - One<Float>()) < static_cast<Float>(1e-3)
                            && std::abs(y(at) - One<Float>()) < static_cast<Float>(1e-3)
                            && std::abs(z(at) - One<Float>()) < static_cast<Float>(1e-3)
                        ? 1 : 0;
                }
                Assert::AreEqual(8, touching, L"as tight as the house", LINE_INFO());
            }
            Assert::AreEqual(ASizeT{1}, landscapeCuts(model).size(), L"without a scene the ball alone", LINE_INFO());
        }
    };
}
