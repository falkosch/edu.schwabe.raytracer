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
            form.bottomRadius = 0.25f;
            form.topRadius = 0.75f;
        };
        add(FormKind::Cone, changeRadii);
        add(FormKind::RoundCone, changeRadii);
        add(FormKind::Capsule, [](FormModel& form) { form.radius = 0.25f; });
        add(FormKind::RoundBox, [](FormModel& form)
        {
            form.size = Float3(2.f, 1.f, 0.5f);
            form.rounding = 0.1f;
        });
        add(FormKind::RoundedCylinder, [](FormModel& form)
        {
            form.radius = 0.5f;
            form.rounding = 0.1f;
        });
        add(FormKind::Torus, [](FormModel& form) { form.tubeRadius = 0.125f; });
        add(FormKind::CappedTorus, [](FormModel& form)
        {
            form.tubeRadius = 0.125f;
            form.angle = 90.f;
        });
        add(FormKind::Link, [](FormModel& form)
        {
            form.tubeRadius = 0.125f;
            form.width = 0.75f;
        });
        add(FormKind::Pyramid, [](FormModel& form)
        {
            form.bottomSize = Float2(2.f, 1.f);
            form.topSize = Float2(1.f, 0.5f);
        });
        for (const auto kind : {
                 FormKind::Wedge, FormKind::TriangularPrism, FormKind::HexagonalPrism, FormKind::Octahedron,
                 FormKind::QuarticSphere
             })
        {
            add(kind, [](FormModel&) {});
        }
        add(FormKind::Goursat, [](FormModel& form) { form.hollowness = -0.25f; });
        return forms;
    }
}
