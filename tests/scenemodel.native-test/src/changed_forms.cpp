#include "changed_forms.h"

namespace scenemodel::test
{
    std::vector<FormModel> plainAndChangedForms()
    {
        std::vector<FormModel> forms;
        const auto add = [&](const FormKind kind, auto&& change)
        {
            forms.push_back(FormModel::of(kind));
            auto changed = FormModel::of(kind);
            change(changed);
            forms.push_back(changed);
        };
        add(FormKind::Sphere, [](FormModel&) {});
        add(FormKind::Box, [](FormModel& form) { form.boxMapping = raytracer::BoxTextureMapping::Spherical; });
        add(FormKind::Plane, [](FormModel&) {});
        add(FormKind::Disc, [](FormModel&) {});
        add(FormKind::Cylinder, [](FormModel&) {});
        const auto changeRadii = [](FormModel& form)
        {
            form.bottomRadius = static_cast<Float>(0.25);
            form.topRadius = static_cast<Float>(0.75);
        };
        add(FormKind::Cone, changeRadii);
        add(FormKind::RoundCone, changeRadii);
        add(FormKind::Capsule, [](FormModel& form) { form.radius = static_cast<Float>(0.25); });
        add(FormKind::RoundBox, [](FormModel& form)
        {
            form.size = Float3(Two<Float>(), One<Float>(), Half<Float>());
            form.rounding = static_cast<Float>(0.1);
        });
        add(FormKind::RoundedCylinder, [](FormModel& form)
        {
            form.radius = Half<Float>();
            form.rounding = static_cast<Float>(0.1);
        });
        add(FormKind::Torus, [](FormModel& form) { form.tubeRadius = static_cast<Float>(0.125); });
        add(FormKind::CappedTorus, [](FormModel& form)
        {
            form.tubeRadius = static_cast<Float>(0.125);
            form.angle = static_cast<Float>(90);
        });
        add(FormKind::Link, [](FormModel& form)
        {
            form.tubeRadius = static_cast<Float>(0.125);
            form.width = static_cast<Float>(0.75);
        });
        add(FormKind::Pyramid, [](FormModel& form)
        {
            form.bottomSize = Float2(Two<Float>(), One<Float>());
            form.topSize = Float2(One<Float>(), Half<Float>());
        });
        for (const auto kind : {
                 FormKind::Wedge, FormKind::TriangularPrism, FormKind::HexagonalPrism, FormKind::Octahedron,
                 FormKind::QuarticSphere
             })
        {
            add(kind, [](FormModel&) {});
        }
        add(FormKind::Goursat, [](FormModel& form) { form.hollowness = static_cast<Float>(-0.25); });
        return forms;
    }
}
