#include "scenemodel_tests.h"

namespace scenemodel::test
{
    // Every member counts in ==, and every component of the vectors
    TEST_CLASS (LightModelTest)
    {
        public
        :
        static LightModel given()
        {
            LightModel light;
            light.name = "key";
            light.description = "from the left";
            light.type = LightType::Box;
            light.position = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            light.direction = Float3(Zero<Float>(), One<Float>(), One<Float>());
            light.angularRadius = Half<Float>();
            light.anchor = Float3(NegativeOne<Float>(), Half<Float>(), Two<Float>());
            light.color = Color::blackbody(static_cast<Float>(3000));
            light.brightness = Two<Float>();
            light.radius = static_cast<Float>(0.25);
            light.size = Float3(One<Float>(), Half<Float>(), Two<Float>());
            light.rotation = Float3(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(30));
            light.emittingFaces = LightModel::faceBit(1, false);
            light.target = Float3(Zero<Float>(), Half<Float>(), NegativeOne<Float>());
            light.roll = static_cast<Float>(20);
            light.spot.emitter = {
                SpotOutlineShape::Rectangle, static_cast<Float>(0.03),
                Float2(static_cast<Float>(0.1), static_cast<Float>(0.05))
            };
            light.spot.shutter = {
                SpotOutlineShape::Disc, static_cast<Float>(0.12),
                Float2(static_cast<Float>(0.3), static_cast<Float>(0.2))
            };
            light.spot.length = static_cast<Float>(0.25);
            light.spot.filter = SpotFilter::Honeycomb;
            light.spot.cutoffAngle = static_cast<Float>(35);
            light.spot.housing = true;
            light.form = FormModel::of(FormKind::RoundCone);
            light.scale = Float3(Half<Float>(), One<Float>(), Two<Float>());
            light.profile = "panel";
            light.opening = {
                PhotometricOpeningKind::Rectangle, Two<Float>(),
                Float2(static_cast<Float>(1.2), static_cast<Float>(0.3))
            };
            return light;
        }

        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(LightModel{} == LightModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByName)
        {
            {
                auto changed = given();
                changed.name = "fill";
                Assert::IsFalse(changed == given(), L"changed.name = 'fill';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.name = 'fill';", LINE_INFO());
            }
        }

        TEST_METHOD(differsByDescription)
        {
            {
                auto changed = given();
                changed.description = "from the right";
                Assert::IsFalse(changed == given(), L"changed.description = 'from the right';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.description = 'from the right';", LINE_INFO());
            }
        }

        TEST_METHOD(differsByType)
        {
            {
                auto changed = given();
                changed.type = LightType::Sphere;
                Assert::IsFalse(changed == given(), L"changed.type = LightType::Sphere;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.type = LightType::Sphere;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByPosition)
        {
            {
                auto changed = given();
                changed.position[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.position[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.position[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.position[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.position[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.position[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.position[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByDirection)
        {
            {
                auto changed = given();
                changed.direction[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.direction[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.direction[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.direction[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.direction[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.direction[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.direction[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.direction[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.direction[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAngularRadius)
        {
            {
                auto changed = given();
                changed.angularRadius += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.angularRadius += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.angularRadius += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByShowsDisc)
        {
            {
                auto changed = given();
                changed.showsDisc = true;
                Assert::IsFalse(changed == given(), L"changed.showsDisc = true;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.showsDisc = true;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAnchor)
        {
            for (auto component = 0; component < 3; ++component)
            {
                auto changed = given();
                (*changed.anchor)[component] += One<Float>();
                Assert::IsFalse(changed == given(), L"(*changed.anchor)[component] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"(*changed.anchor)[component] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.anchor.reset();
                Assert::IsFalse(changed == given(), L"changed.anchor.reset();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.anchor.reset();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByColor)
        {
            {
                auto changed = given();
                changed.color = Color::blackbody(static_cast<Float>(4000));
                Assert::IsFalse(
                    changed == given(), L"changed.color = Color::blackbody(static_cast<Float>(4000));", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.color = Color::blackbody(static_cast<Float>(4000));", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.color.space = ColorSpace::LinearSRGB;
                Assert::IsFalse(changed == given(), L"changed.color.space = ColorSpace::LinearSRGB;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.color.space = ColorSpace::LinearSRGB;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByBrightness)
        {
            {
                auto changed = given();
                changed.brightness += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.brightness += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.brightness += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByGel)
        {
            {
                auto changed = given();
                changed.gel = Color::grey(Half<Float>());
                Assert::IsFalse(changed == given(), L"changed.gel = Color::grey(Half<Float>());", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.gel = Color::grey(Half<Float>());", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRadius)
        {
            {
                auto changed = given();
                changed.radius += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.radius += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.radius += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsBySize)
        {
            {
                auto changed = given();
                changed.size[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.size[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.size[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.size[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.size[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.size[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.size[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.size[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.size[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRotation)
        {
            {
                auto changed = given();
                changed.rotation[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.rotation[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.rotation[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.rotation[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.rotation[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.rotation[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.rotation[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByEmittingFaces)
        {
            {
                auto changed = given();
                changed.emittingFaces = LightModel::AllFaces;
                Assert::IsFalse(changed == given(), L"changed.emittingFaces = LightModel::AllFaces;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.emittingFaces = LightModel::AllFaces;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByTarget)
        {
            {
                auto changed = given();
                changed.target[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.target[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.target[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.target[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.target[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.target[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.target[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.target[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.target[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRoll)
        {
            {
                auto changed = given();
                changed.roll += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.roll += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.roll += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByForm)
        {
            {
                auto changed = given();
                changed.form = FormModel::of(FormKind::Torus);
                Assert::IsFalse(changed == given(), L"changed.form = FormModel::of(FormKind::Torus);", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.form = FormModel::of(FormKind::Torus);", LINE_INFO());
            }
        }

        TEST_METHOD(differsByScale)
        {
            for (auto component = 0; component < 3; ++component)
            {
                auto changed = given();
                changed.scale[component] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.scale[component] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scale[component] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByProfileAndOpening)
        {
            {
                auto changed = given();
                changed.profile = "pendant";
                Assert::IsFalse(changed == given(), L"changed.profile = 'pendant';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.profile = 'pendant';", LINE_INFO());
            }
            {
                auto changed = given();
                changed.opening.kind = PhotometricOpeningKind::Ellipse;
                Assert::IsFalse(changed == given(), L"changed.opening.kind = Ellipse;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.opening.kind = Ellipse;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.opening.scale += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.opening.scale += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.opening.scale += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.opening.size[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.opening.size[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.opening.size[1] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByTextureHoneycombAndFalloff)
        {
            {
                auto changed = given();
                changed.texture.image = "screen";
                Assert::IsFalse(changed == given(), L"changed.texture.image = 'screen';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.texture.image = 'screen';", LINE_INFO());
            }
            for (auto face = Zero<ASizeT>(); face < LightTextureModel::FaceCount; ++face)
            {
                auto changed = given();
                changed.texture.faces[face] = "screen";
                Assert::IsFalse(changed == given(), L"changed.texture.faces[face] = 'screen';", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.texture.faces[face] = 'screen';", LINE_INFO());
            }
            {
                auto changed = given();
                changed.texture.mode = LightTextureMode::Filter;
                Assert::IsFalse(changed == given(), L"changed.texture.mode = Filter;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.texture.mode = Filter;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.honeycomb += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.honeycomb += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.honeycomb += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.falloff += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.falloff += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.falloff += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.temperature = static_cast<Float>(50);
                Assert::IsFalse(changed == given(), L"changed.temperature = 50;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.temperature = 50;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.efficacy = static_cast<Float>(100);
                Assert::IsFalse(changed == given(), L"changed.efficacy = 100;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.efficacy = 100;", LINE_INFO());
            }
        }

        TEST_METHOD(differsBySpot)
        {
            {
                auto changed = given();
                changed.spot.emitter.shape = SpotOutlineShape::Disc;
                Assert::IsFalse(changed == given(), L"changed.spot.emitter.shape = SpotOutlineShape::Disc;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.spot.emitter.shape = SpotOutlineShape::Disc;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.spot.emitter.radius += static_cast<Float>(0.01);
                Assert::IsFalse(
                    changed == given(), L"changed.spot.emitter.radius += static_cast<Float>(0.01);", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.spot.emitter.radius += static_cast<Float>(0.01);", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.spot.emitter.size[0] += static_cast<Float>(0.01);
                Assert::IsFalse(
                    changed == given(), L"changed.spot.emitter.size[0] += static_cast<Float>(0.01);", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.spot.emitter.size[0] += static_cast<Float>(0.01);", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.spot.emitter.size[1] += static_cast<Float>(0.01);
                Assert::IsFalse(
                    changed == given(), L"changed.spot.emitter.size[1] += static_cast<Float>(0.01);", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.spot.emitter.size[1] += static_cast<Float>(0.01);", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.spot.shutter.shape = SpotOutlineShape::Rectangle;
                Assert::IsFalse(changed == given(), L"changed.spot.shutter.shape = SpotOutlineShape::Rectangle;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.spot.shutter.shape = SpotOutlineShape::Rectangle;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.spot.shutter.radius += static_cast<Float>(0.01);
                Assert::IsFalse(
                    changed == given(), L"changed.spot.shutter.radius += static_cast<Float>(0.01);", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.spot.shutter.radius += static_cast<Float>(0.01);", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.spot.shutter.size[0] += static_cast<Float>(0.01);
                Assert::IsFalse(
                    changed == given(), L"changed.spot.shutter.size[0] += static_cast<Float>(0.01);", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.spot.shutter.size[0] += static_cast<Float>(0.01);", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.spot.shutter.size[1] += static_cast<Float>(0.01);
                Assert::IsFalse(
                    changed == given(), L"changed.spot.shutter.size[1] += static_cast<Float>(0.01);", LINE_INFO()
                );
                Assert::IsTrue(
                    changed != given(), L"changed.spot.shutter.size[1] += static_cast<Float>(0.01);", LINE_INFO()
                );
            }
            {
                auto changed = given();
                changed.spot.length += static_cast<Float>(0.1);
                Assert::IsFalse(changed == given(), L"changed.spot.length += static_cast<Float>(0.1);", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.spot.length += static_cast<Float>(0.1);", LINE_INFO());
            }
            {
                auto changed = given();
                changed.spot.filter = SpotFilter::Passthrough;
                Assert::IsFalse(changed == given(), L"changed.spot.filter = SpotFilter::Passthrough;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.spot.filter = SpotFilter::Passthrough;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.spot.cutoffAngle += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.spot.cutoffAngle += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.spot.cutoffAngle += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.spot.housing = false;
                Assert::IsFalse(changed == given(), L"changed.spot.housing = false;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.spot.housing = false;", LINE_INFO());
            }
        }
    };
}
