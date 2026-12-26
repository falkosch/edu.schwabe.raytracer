#include "raytracerui_tests.h"

#include <ScenePicker.h>
#include <ScreenProjection.h>

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>

namespace raytracerui::test
{
    namespace
    {
        raytracer::Scene makeScene()
        {
            return raytracer::Scene{
                std::make_unique<raytracer::WideKDTreeTraverser<raytracer::SceneIntersection>>(),
                std::make_unique<raytracer::ObjectSAHKDTreeBalancer>()
            };
        }

        // Seen from the start camera ([0, 0, 3.2] towards the origin): a point light at the upper right, a sphere
        // light at the upper left, a ball below the middle, a directional light anchored at the lower left, a spot's
        // opening above the middle facing the camera, a photometric light's opening (0.3 across) at the lower right
        // facing the camera, a photometric light without an opening at the bottom; nothing behind them
        SceneModel pickingScene()
        {
            SceneModel scene;
            scene.name = "picking";
            LightModel point;
            point.name = "point";
            point.position = Float3(static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>());
            scene.lights.push_back(point);
            LightModel sphere;
            sphere.name = "sphere";
            sphere.type = LightType::Sphere;
            sphere.position = Float3(static_cast<Float>(-0.6), static_cast<Float>(0.4), Zero<Float>());
            sphere.radius = static_cast<Float>(0.15);
            scene.lights.push_back(sphere);
            LightModel sun;
            sun.name = "sun";
            sun.type = LightType::Directional;
            sun.anchor = Float3(static_cast<Float>(-0.6), -Half<Float>(), Zero<Float>());
            scene.lights.push_back(sun);
            LightModel spot;
            spot.name = "spot";
            spot.type = LightType::Spot;
            spot.position = Float3(Zero<Float>(), static_cast<Float>(0.6), Zero<Float>());
            spot.target = Float3(Zero<Float>(), static_cast<Float>(0.6), static_cast<Float>(3.2));
            scene.lights.push_back(spot);
            LightModel luminaire;
            luminaire.name = "luminaire";
            luminaire.type = LightType::Photometric;
            luminaire.position = Float3(static_cast<Float>(0.6), -Half<Float>(), Zero<Float>());
            luminaire.target = Float3(static_cast<Float>(0.6), -Half<Float>(), static_cast<Float>(3.2));
            luminaire.profile = "downlight";
            luminaire.opening.kind = PhotometricOpeningKind::Ellipse;
            luminaire.opening.size = Float2(static_cast<Float>(0.3));
            scene.lights.push_back(luminaire);
            LightModel profilePoint;
            profilePoint.name = "profile point";
            profilePoint.type = LightType::Photometric;
            profilePoint.position = Float3(Zero<Float>(), static_cast<Float>(-0.95), Zero<Float>());
            profilePoint.target = Float3(Zero<Float>(), NegativeTwo<Float>(), Zero<Float>());
            profilePoint.profile = "downlight";
            scene.lights.push_back(profilePoint);
            ObjectModel ball;
            ball.name = "ball";
            ball.placement.scale = Float3(static_cast<Float>(0.3));
            ball.placement.translation = Float3(Zero<Float>(), static_cast<Float>(-0.3), Zero<Float>());
            scene.objects.push_back(ball);
            return scene;
        }

        SceneModel generatePickingScene()
        {
            return pickingScene();
        }

        constexpr SceneEntry PickingScene{"Tests", "picking", "Picking", nullptr, &generatePickingScene};

        // Keeps the pass index map of the first render
        struct MapObserver final : raytracer::RaytraceObserver
        {
            std::mutex mutex;
            std::condition_variable rendered;
            std::shared_ptr<raytracer::PassIndexMap> map;

            void notifyUpdate(const raytracer::RaytraceConfiguration& configuration) override
            {
                std::lock_guard lock(mutex);
                map = configuration.passIndexMap;
                rendered.notify_all();
            }
        };

        // The window of 200 x 200 pixels the start camera shows the scene in, its image rendered at 100 x 100 (a fast
        // preview stretched over the window), Whitted ray tracing without reflections
        struct PickingFixture
        {
            raytracer::Scene scene = makeScene();
            raytracer::Resources resources;
            std::function<void()> pending;
            SceneSession session{scene, resources, [this](std::function<void()> work) { pending = std::move(work); }};
            raytracer::Camera camera;
            ScenePicker picker;

            PickingFixture()
            {
                session.open(PickingScene, 0, true);
                camera.setProjection(
                    static_cast<Float>(45), Float2(static_cast<Float>(200)),
                    Float2(static_cast<Float>(0.01), Two<Float>())
                );
                camera.setViewMatrix(compileCamera(session.model().camera));

                MapObserver observer;
                raytracer::RaytraceParameters parameters{};
                parameters.visibilityCutoff = static_cast<Float>(1.0 / 512.0);
                parameters.sceneShader = &scene;
                parameters.cullingOrientation = -1;
                parameters.resolution = Size2(100, 100);
                parameters.perspectiveZPlanes = Float2(static_cast<Float>(0.01), Two<Float>());
                parameters.perspectiveFOV = static_cast<Float>(45);
                parameters.samplingFactor = One<Float>();
                parameters.observer = &observer;
                parameters.camera = &camera;
                raytracer::Raytracer raytracer;
                std::unique_lock lock(observer.mutex);
                raytracer.trigger(parameters);
                observer.rendered.wait(lock, [&] { return observer.map != nullptr; });
                picker.setImage(observer.map, session.compiledLayout());
            }

            [[nodiscard]] ScreenProjection projection() const
            {
                return {camera, Size2(200, 200)};
            }

            // Where the point of the world shows in the window
            [[nodiscard]] Float2 windowOf(const Float3& point) const
            {
                return *projection().toWindow(Float4(point[0], point[1], point[2], One<Float>()));
            }

            [[nodiscard]] SceneSelection pick(const Float2& window, const InteractionMode mode) const
            {
                return picker.pick(window, mode, session, projection());
            }
        };

        const SceneSelection Nothing{};
        const SceneSelection PointLight{SelectionKind::Light, 0};
        const SceneSelection SphereLight{SelectionKind::Light, 1};
        const SceneSelection Sun{SelectionKind::Light, 2};
        const SceneSelection Spot{SelectionKind::Light, 3};
        const SceneSelection Luminaire{SelectionKind::Light, 4};
        const SceneSelection ProfilePoint{SelectionKind::Light, 5};
        const SceneSelection Ball{SelectionKind::Object, 0};
    }

    TEST_CLASS (ScenePickerTest)
    {
        public
        :
        // Object mode picks the objects the image shows, Light mode the lights (a sphere light by its glowing object,
        // a point light by its box), Camera mode nothing
        TEST_METHOD(picksWhatTheImageShowsByTheMode)
        {
            enterDataDirectory();
            const PickingFixture fixture;
            const auto ball = fixture.windowOf(Float3(Zero<Float>(), static_cast<Float>(-0.3), Zero<Float>()));
            const auto sphereLight =
                fixture.windowOf(Float3(static_cast<Float>(-0.6), static_cast<Float>(0.4), Zero<Float>()));
            const auto pointLight =
                fixture.windowOf(Float3(static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>()));
            const auto corner = Float2(static_cast<Float>(5));

            Assert::IsTrue(fixture.pick(ball, InteractionMode::Object) == Ball, L"Object mode: the ball", LINE_INFO());
            Assert::IsTrue(fixture.pick(sphereLight, InteractionMode::Object) == Nothing, L"Object mode: no light",
                           LINE_INFO());
            Assert::IsTrue(fixture.pick(pointLight, InteractionMode::Object) == Nothing, L"Object mode: no light",
                           LINE_INFO());

            Assert::IsTrue(fixture.pick(ball, InteractionMode::Light) == Nothing, L"Light mode: no object",
                           LINE_INFO());
            Assert::IsTrue(fixture.pick(sphereLight, InteractionMode::Light) == SphereLight,
                           L"Light mode: the sphere light's sphere", LINE_INFO());
            Assert::IsTrue(fixture.pick(pointLight, InteractionMode::Light) == PointLight,
                           L"Light mode: the point light's box", LINE_INFO());

            for (const auto& window : {ball, sphereLight, pointLight})
            {
                Assert::IsTrue(fixture.pick(window, InteractionMode::Camera) == Nothing, L"Camera mode: nothing",
                               LINE_INFO());
            }

            for (const auto mode : {InteractionMode::Camera, InteractionMode::Object, InteractionMode::Light})
            {
                Assert::IsTrue(fixture.pick(corner, mode) == Nothing, L"nothing in the corner", LINE_INFO());
            }
        }

        // A point light's box shows PointLightBoxPixels wide: the cursor picks it up to half that from the light
        TEST_METHOD(pointLightsPickByTheirBoxes)
        {
            enterDataDirectory();
            const PickingFixture fixture;
            const auto pointLight =
                fixture.windowOf(Float3(static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>()));
            const auto beside = [&](const Float offset) { return pointLight + Float2(offset, Zero<Float>()); };
            Assert::IsTrue(
                fixture.pick(beside(static_cast<Float>(9)), InteractionMode::Light) == PointLight, L"within the box",
                LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(beside(static_cast<Float>(-9)), InteractionMode::Light) == PointLight, L"within the box",
                LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(beside(static_cast<Float>(14)), InteractionMode::Light) == Nothing, L"beside the box",
                LINE_INFO()
            );
        }

        // Light mode picks a background's portals, which the image doesn't show, by their rectangles: where the
        // cursor points at no light, the first one its ray passes through
        TEST_METHOD(portalsPickByTheirRectanglesAfterTheLights)
        {
            enterDataDirectory();
            PickingFixture fixture;
            const SceneSelection small{SelectionKind::Portal, 0};
            const SceneSelection large{SelectionKind::Portal, 1};
            PortalModel portal;
            portal.position = Float3(static_cast<Float>(0.6), static_cast<Float>(-0.05), Zero<Float>());
            portal.size = Float2(static_cast<Float>(0.2));
            fixture.session.edit().background.portals.push_back(portal);
            const auto middle = fixture.windowOf(portal.position);
            const auto beside = middle + Float2(static_cast<Float>(-12), Zero<Float>());

            // a colour background takes no portals
            Assert::IsTrue(fixture.pick(middle, InteractionMode::Light) == Nothing, L"none of a colour", LINE_INFO());
            fixture.session.edit().background.kind = BackgroundKind::Sky;
            Assert::IsTrue(fixture.pick(middle, InteractionMode::Light) == small, L"the portal", LINE_INFO());
            Assert::IsTrue(fixture.pick(beside, InteractionMode::Light) == Nothing, L"beside it", LINE_INFO());
            Assert::IsTrue(fixture.pick(middle, InteractionMode::Object) == Nothing, L"Object mode", LINE_INFO());
            Assert::IsTrue(fixture.pick(middle, InteractionMode::Camera) == Nothing, L"Camera mode", LINE_INFO());

            // a window before everything, facing away from the camera: the lights behind it still pick,
            // and the small portal behind it doesn't
            PortalModel window;
            window.position = Float3(Zero<Float>(), Zero<Float>(), One<Float>());
            window.rotation = Float3(Zero<Float>(), static_cast<Float>(180), Zero<Float>());
            window.size = Float2(static_cast<Float>(10));
            fixture.session.edit().background.portals.push_back(window);
            const auto sphereLight =
                fixture.windowOf(Float3(static_cast<Float>(-0.6), static_cast<Float>(0.4), Zero<Float>()));
            const auto pointLight =
                fixture.windowOf(Float3(static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>()));
            Assert::IsTrue(fixture.pick(sphereLight, InteractionMode::Light) == SphereLight, L"a light first",
                           LINE_INFO());
            Assert::IsTrue(fixture.pick(pointLight, InteractionMode::Light) == PointLight, L"a point light first",
                           LINE_INFO());
            Assert::IsTrue(fixture.pick(middle, InteractionMode::Light) == large, L"the nearer portal", LINE_INFO());
            Assert::IsTrue(fixture.pick(Float2(static_cast<Float>(5)), InteractionMode::Light) == large,
                           L"the window in the corner", LINE_INFO());
        }

        // Object mode picks a fog, which the image doesn't show as a surface, by the handle at its middle before anything
        // in the image, and by its box where the image shows no object; one that is everywhere has neither
        TEST_METHOD(fogsPickByTheirHandlesAndBehindTheObjectsByTheirBoxes)
        {
            enterDataDirectory();
            PickingFixture fixture;
            const SceneSelection steam{SelectionKind::Fog, 1};
            const SceneSelection cloud{SelectionKind::Fog, 2};
            const auto ballAt = Float3(Zero<Float>(), static_cast<Float>(-0.3), Zero<Float>());
            const auto ball = fixture.windowOf(ballAt);
            auto& fogs = fixture.session.edit().fogs;
            fogs.emplace_back();
            FogModel around;
            around.shape = raytracer::FogShape::Ellipsoid;
            around.position = ballAt;
            around.size = Float3(static_cast<Float>(1.2));
            fogs.push_back(around);
            FogModel large;
            large.shape = raytracer::FogShape::Box;
            large.position = Float3(static_cast<Float>(0.9), static_cast<Float>(0.9), NegativeOne<Float>());
            large.size = Float3(static_cast<Float>(0.6));
            fogs.push_back(large);
            fixture.session.commit();
            fixture.pending();

            const auto beside = [](const Float2& window, const Float offset)
            {
                return window + Float2(offset, Zero<Float>());
            };
            Assert::IsTrue(fixture.pick(ball, InteractionMode::Object) == steam, L"the handle before the ball",
                           LINE_INFO());
            Assert::IsTrue(fixture.pick(beside(ball, static_cast<Float>(14)), InteractionMode::Object) == Ball,
                           L"the ball beside the handle", LINE_INFO());
            const auto air = fixture.windowOf(ballAt + Float3(static_cast<Float>(0.45), Zero<Float>(), Zero<Float>()));
            Assert::IsTrue(fixture.pick(air, InteractionMode::Object) == steam, L"its box beside the ball",
                           LINE_INFO());
            const auto inCloud = fixture.windowOf(large.position + Float3(static_cast<Float>(-0.2)));
            Assert::IsTrue(fixture.pick(inCloud, InteractionMode::Object) == cloud, L"the other's box", LINE_INFO());
            Assert::IsTrue(fixture.pick(Float2(static_cast<Float>(5)), InteractionMode::Object) == Nothing,
                           L"a fog that is everywhere picks nowhere", LINE_INFO());
            Assert::IsTrue(fixture.pick(ball, InteractionMode::Light) == Nothing, L"Light mode", LINE_INFO());
            Assert::IsTrue(fixture.pick(ball, InteractionMode::Camera) == Nothing, L"Camera mode", LINE_INFO());
        }

        // An image rendered before lights or objects were numbered anew names others: it picks nothing until the
        // next image, while the point lights' boxes (from the model) still pick
        TEST_METHOD(imagesOfAnotherLayoutPickNothing)
        {
            enterDataDirectory();
            PickingFixture fixture;
            const auto ball = fixture.windowOf(Float3(Zero<Float>(), static_cast<Float>(-0.3), Zero<Float>()));
            const auto pointLight =
                fixture.windowOf(Float3(static_cast<Float>(0.6), static_cast<Float>(0.4), Zero<Float>()));

            fixture.session.selection = {SelectionKind::Object, 0};
            fixture.session.duplicateSelection();
            Assert::IsTrue(fixture.pick(ball, InteractionMode::Object) == Nothing, L"the old image", LINE_INFO());
            Assert::IsTrue(fixture.pick(pointLight, InteractionMode::Light) == PointLight, L"the point light's box",
                           LINE_INFO());
        }

        // A photometric light with an opening picks by its glowing object (radius 0.15: about 11 pixels), one without
        // by a point light's box; neither in Object mode
        TEST_METHOD(photometricLightsPickByTheirOpeningsOrTheirBoxes)
        {
            enterDataDirectory();
            const PickingFixture fixture;
            const auto opening = fixture.windowOf(Float3(static_cast<Float>(0.6), -Half<Float>(), Zero<Float>()));
            const auto point = fixture.windowOf(Float3(Zero<Float>(), static_cast<Float>(-0.95), Zero<Float>()));
            const auto beside = [](const Float2& window, const Float offset)
            {
                return window + Float2(offset, Zero<Float>());
            };
            Assert::IsTrue(fixture.session.lightInfo(4).compiled, L"a glowing object for the opening", LINE_INFO());
            Assert::IsFalse(fixture.session.lightInfo(5).compiled, L"none for the point", LINE_INFO());
            Assert::IsTrue(fixture.pick(opening, InteractionMode::Light) == Luminaire, L"the opening", LINE_INFO());
            Assert::IsTrue(
                fixture.pick(beside(opening, static_cast<Float>(8)), InteractionMode::Light) == Luminaire,
                L"within the opening", LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(beside(opening, static_cast<Float>(16)), InteractionMode::Light) == Nothing,
                L"beside the opening", LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(beside(point, static_cast<Float>(9)), InteractionMode::Light) == ProfilePoint,
                L"within the point's box", LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(beside(point, static_cast<Float>(14)), InteractionMode::Light) == Nothing,
                L"beside the box", LINE_INFO()
            );
            for (const auto& window : {opening, point})
            {
                Assert::IsTrue(fixture.pick(window, InteractionMode::Object) == Nothing, L"Object mode: no light",
                               LINE_INFO());
            }
        }

        // A spot light picks by its glowing opening (radius 0.1: about 7.5 pixels), a directional light by the box at its
        // anchor; neither in Object mode
        TEST_METHOD(spotsPickByTheirOpeningsAndDirectionalLightsByTheirAnchors)
        {
            enterDataDirectory();
            const PickingFixture fixture;
            const auto opening = fixture.windowOf(Float3(Zero<Float>(), static_cast<Float>(0.6), Zero<Float>()));
            const auto anchor = fixture.windowOf(Float3(static_cast<Float>(-0.6), -Half<Float>(), Zero<Float>()));
            Assert::IsTrue(fixture.pick(opening, InteractionMode::Light) == Spot, L"the spot's opening", LINE_INFO());
            Assert::IsTrue(
                fixture.pick(opening + Float2(static_cast<Float>(12), Zero<Float>()), InteractionMode::Light)
                    == Nothing,
                L"beside the opening", LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(anchor + Float2(static_cast<Float>(8), Zero<Float>()), InteractionMode::Light) == Sun,
                L"the anchor's box", LINE_INFO()
            );
            Assert::IsTrue(
                fixture.pick(anchor + Float2(static_cast<Float>(14), Zero<Float>()), InteractionMode::Light) == Nothing,
                L"beside the box", LINE_INFO()
            );
            for (const auto& window : {opening, anchor})
            {
                Assert::IsTrue(fixture.pick(window, InteractionMode::Object) == Nothing, L"Object mode: no light",
                               LINE_INFO());
            }
        }
    };
}
