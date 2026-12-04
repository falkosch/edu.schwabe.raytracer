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
                Assert::AreEqual(1.f, max3(bounding.maximum), 1e-6f, name.c_str(), LINE_INFO());
                Assert::AreEqual(1.f, max3(-bounding.minimum), 1e-6f, name.c_str(), LINE_INFO());
                Assert::AreEqual(y(bounding.maximum), -y(bounding.minimum), 1e-6f, name.c_str(), LINE_INFO());
            }
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Plane))->isInfinite(), L"the plane", LINE_INFO());
            Assert::IsTrue(compileForm(FormModel::of(FormKind::Mesh)) == nullptr, L"meshes are loaded", LINE_INFO());
        }

        TEST_METHOD(parametersReachTheForms)
        {
            const auto cylinder = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cylinder));
            Assert::AreEqual(1.f, cylinder.topRadius, L"a cylinder is as wide at its top", LINE_INFO());
            const auto cone = compiledAs<raytracer::CappedCone>(FormModel::of(FormKind::Cone));
            Assert::AreEqual(0.f, cone.topRadius, L"a cone ends in its apex", LINE_INFO());

            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(2.f, 1.f, 0.6f);
            model.rounding = 0.1f;
            const auto box = compiledAs<raytracer::RoundBox>(model);
            Assert::AreEqual(0.5f, y(box.halfExtents), L"half the size", LINE_INFO());
            Assert::AreEqual(0.1f, box.radius, L"rounding", LINE_INFO());

            model = FormModel::of(FormKind::CappedTorus);
            model.angle = 180.f;
            model.tubeRadius = 0.2f;
            const auto torus = compiledAs<raytracer::CappedTorus>(model);
            Assert::AreEqual(0.5f * Pi<Float>(), torus.halfAngle, 1e-6f, L"half the angle", LINE_INFO());
            Assert::AreEqual(0.2f, torus.tubeRadius, L"tube radius", LINE_INFO());

            model = FormModel::of(FormKind::Link);
            model.width = 0.8f;
            const auto link = compiledAs<raytracer::Link>(model);
            Assert::AreEqual(0.4f, link.halfWidth, L"half the width", LINE_INFO());

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(2.f, 1.f);
            model.topSize = Float2(0.5f, 0.f);
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::AreEqual(0.5f, y(pyramid.bottomHalfSize), L"half the bottom along z", LINE_INFO());
            Assert::AreEqual(0.25f, x(pyramid.topHalfSize), L"half the top along x", LINE_INFO());

            model = FormModel::of(FormKind::Goursat);
            model.hollowness = 0.2f;
            Assert::AreEqual(0.2f, compiledAs<raytracer::Goursat>(model).hollowness, L"hollowness", LINE_INFO());
            model.hollowness = 1.f;
            Assert::AreEqual(0.9f, compiledAs<raytracer::Goursat>(model).hollowness, L"at most", LINE_INFO());
        }

        // What an editor or a file can combine
        TEST_METHOD(parametersThatDontFitTogetherAreTakenAsFarAsTheyDo)
        {
            auto model = FormModel::of(FormKind::RoundBox);
            model.size = Float3(2.f, 0.4f, 2.f);
            model.rounding = 5.f;
            Assert::AreEqual(
                0.2f, compiledAs<raytracer::RoundBox>(model).radius, L"half the smallest side", LINE_INFO()
            );

            model = FormModel::of(FormKind::RoundedCylinder);
            model.radius = 0.3f;
            model.rounding = 5.f;
            Assert::AreEqual(
                0.3f, compiledAs<raytracer::RoundedCylinder>(model).rounding, L"the cylinder's radius", LINE_INFO()
            );

            model = FormModel::of(FormKind::Link);
            model.width = 0.4f;
            model.tubeRadius = 0.5f;
            Assert::AreEqual(
                0.1f, compiledAs<raytracer::Link>(model).tubeRadius, L"a quarter of the width", LINE_INFO()
            );

            model = FormModel::of(FormKind::Cone);
            model.bottomRadius = 0.f;
            Assert::IsTrue(compiledAs<raytracer::CappedCone>(model).bottomRadius > 0.f, L"some cone", LINE_INFO());

            model = FormModel::of(FormKind::Pyramid);
            model.bottomSize = Float2(2.f, 0.f);
            const auto pyramid = compiledAs<raytracer::TruncatedPyramid>(model);
            Assert::IsTrue(y(pyramid.bottomHalfSize) > 0.f, L"some depth", LINE_INFO());
            Assert::AreEqual(1.f, x(pyramid.bottomHalfSize), L"its width as it is", LINE_INFO());
        }
    };
}
