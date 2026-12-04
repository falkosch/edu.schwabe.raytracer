#include "scenemodel_tests.h"

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>

namespace scenemodel::test
{
    namespace
    {
        template <typename FormType>
        FormType compiledAs(const FormModel& model)
        {
            const auto form = compileForm(model);
            const auto* found = dynamic_cast<const FormType*>(form.get());
            Assert::IsNotNull(found, L"the form's type", LINE_INFO());
            return *found;
        }
    }

    TEST_CLASS (FormCompilationTest)
    {
        public
        :
        // A placement's scale and anchor count on it
        TEST_METHOD(formsReachFromMinusOneToOneAroundTheirOrigin)
        {
            for (const auto kind : {
                     FormKind::Sphere, FormKind::Box, FormKind::Disc, FormKind::Cylinder, FormKind::Cone,
                     FormKind::Capsule, FormKind::RoundCone, FormKind::RoundBox, FormKind::RoundedCylinder,
                     FormKind::Torus, FormKind::CappedTorus, FormKind::Link, FormKind::Pyramid,
                     FormKind::Wedge, FormKind::HexagonalPrism, FormKind::Octahedron, FormKind::QuarticSphere,
                     FormKind::Goursat
                 })
            {
                const auto form = compileForm(FormModel::of(kind));
                const auto name = L"kind " + std::to_wstring(static_cast<int>(kind));
                Assert::IsTrue(form != nullptr, name.c_str(), LINE_INFO());
                const auto bounding = form->getBounding();
                Assert::AreEqual(
                    One<Float>(), max3(bounding.maximum), static_cast<Float>(1e-6), name.c_str(), LINE_INFO()
                );
                Assert::AreEqual(
                    One<Float>(), max3(-bounding.minimum), static_cast<Float>(1e-6), name.c_str(), LINE_INFO()
                );
                Assert::AreEqual(
                    y(bounding.maximum), -y(bounding.minimum), static_cast<Float>(1e-6), name.c_str(), LINE_INFO()
                );
            }
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Plane))->isInfinite(), L"the plane", LINE_INFO());
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Mesh)) == nullptr, L"meshes are loaded", LINE_INFO());
        }

        TEST_METHOD(parametersReachTheForms)
        {
            const auto cylinder = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cylinder));
            Assert::AreEqual(One<Float>(), cylinder.topRadius, L"a cylinder is as wide at its top", LINE_INFO());
            const auto cone = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cone));
            Assert::AreEqual(Zero<Float>(), cone.topRadius, L"a cone ends in its apex", LINE_INFO());

            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(Two<Float>(), One<Float>(), static_cast<Float>(0.6));
            model.rounding = static_cast<Float>(0.1);
            const auto box = compiledAs<raytracer::RoundBox>(model);
            Assert::AreEqual(Half<Float>(), y(box.halfExtents), L"half the size", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), box.radius, L"rounding", LINE_INFO());

            model = FormModel::of(FormKind::CappedTorus);
            model.angle = static_cast<Float>(180);
            model.tubeRadius = static_cast<Float>(0.2);
            const auto torus = compiledAs<raytracer::CappedTorus>(model);
            Assert::AreEqual(
                Half<Float>() * Pi<Float>(), torus.halfAngle, static_cast<Float>(1e-6), L"half the angle", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(0.2), torus.tubeRadius, L"tube radius", LINE_INFO());

            model = FormModel::of(FormKind::Link);
            model.width = static_cast<Float>(0.8);
            const auto link = compiledAs<raytracer::Link>(model);
            Assert::AreEqual(static_cast<Float>(0.4), link.halfWidth, L"half the width", LINE_INFO());

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(Two<Float>(), One<Float>());
            model.topSize = Float2(Half<Float>(), Zero<Float>());
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::AreEqual(Half<Float>(), y(pyramid.bottomHalfSize), L"half the bottom along z", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), x(pyramid.topHalfSize), L"half the top along x", LINE_INFO());

            model = FormModel::of(FormKind::Goursat);
            model.hollowness = static_cast<Float>(0.2);
            Assert::AreEqual(
                static_cast<Float>(0.2), compiledAs<raytracer::Goursat>(model).hollowness, L"hollowness", LINE_INFO()
            );
            model.hollowness = One<Float>();
            Assert::AreEqual(
                static_cast<Float>(0.9), compiledAs<raytracer::Goursat>(model).hollowness, L"at most", LINE_INFO()
            );
        }

        // What an editor or a file can combine
        TEST_METHOD(parametersThatDontFitTogetherAreTakenAsFarAsTheyDo)
        {
            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(Two<Float>(), static_cast<Float>(0.4), Two<Float>());
            model.rounding = static_cast<Float>(5);
            Assert::AreEqual(
                static_cast<Float>(0.2), compiledAs<raytracer::RoundBox>(model).radius, L"half the smallest side",
                LINE_INFO()
            );

            model = FormModel::of(FormKind::RoundedCylinder);
            model.radius = static_cast<Float>(0.3);
            model.rounding = static_cast<Float>(5);
            Assert::AreEqual(
                static_cast<Float>(0.3), compiledAs<raytracer::RoundedCylinder>(model).rounding,
                L"the cylinder's radius", LINE_INFO()
            );

            model = FormModel::of(FormKind::Link);
            model.width = static_cast<Float>(0.4);
            model.tubeRadius = Half<Float>();
            Assert::AreEqual(
                static_cast<Float>(0.1), compiledAs<raytracer::Link>(model).tubeRadius, L"a quarter of the width",
                LINE_INFO()
            );

            model = FormModel::of(FormKind::Cone);
            model.bottomRadius = Zero<Float>();
            Assert::IsTrue(
                compiledAs<raytracer::CappedCone>(model).bottomRadius > Zero<Float>(), L"some cone", LINE_INFO()
            );

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(Two<Float>(), Zero<Float>());
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::IsTrue(y(pyramid.bottomHalfSize) > Zero<Float>(), L"some depth", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(pyramid.bottomHalfSize), L"its width as it is", LINE_INFO());
        }
    };
}
