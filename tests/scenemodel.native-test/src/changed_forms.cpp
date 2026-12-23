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
        add(FormKind::Lathe, [](FormModel& form)
        {
            // a barrel, its ends closed level to the axis
            form.profile = {
                Float2(Half<Float>(), NegativeOne<Float>()), Float2(One<Float>(), Zero<Float>()),
                Float2(Half<Float>(), One<Float>())
            };
            form.smoothing = static_cast<Float>(20);
        });
        add(FormKind::TubePath, [](FormModel& form)
        {
            // a thin L out of the plane
            form.path = {
                Float3(Zero<Float>(), One<Float>(), Zero<Float>()), Float3(Zero<Float>()),
                Float3(Half<Float>(), Zero<Float>(), static_cast<Float>(0.25))
            };
            form.tubeRadius = static_cast<Float>(0.05);
        });
        add(FormKind::CSG, [](FormModel& form)
        {
            // the union of a thin torus and the default CSG form, turned and placed by its bottom
            form.operation = raytracer::CSGOperation::Union;
            form.operands[0].form = FormModel::of(FormKind::Torus);
            form.operands[0].form.tubeRadius = static_cast<Float>(0.125);
            auto& nested = form.operands[1].form;
            auto& placement = form.operands[1].placement;
            nested = FormModel::of(FormKind::CSG);
            placement.scale = Float3(Half<Float>());
            placement.rotation = Float3(static_cast<Float>(10), static_cast<Float>(20), static_cast<Float>(30));
            placement.anchor = Anchor::Bottom;
            // in brass, its crater red
            form.operands[1].material = MaterialModel{};
            form.operands[1].material->type = MaterialType::Metal;
            form.operands[1].material->color =
                Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.6), static_cast<Float>(0.3));
            nested.operands[1].material = MaterialModel{};
            nested.operands[1].material->color = Color::linearSRGB(Half<Float>(), Zero<Float>(), Zero<Float>());
        });
        add(FormKind::CSGLayer, [](FormModel& form)
        {
            // a ring standing on the plate, the holes on a grid of 3 x 2 x 1, the default CSG form and a mesh as
            // cutouts
            FormOperandModel ring{FormModel::of(FormKind::Torus), {}};
            ring.placement.translation = Float3(Zero<Float>(), static_cast<Float>(0.15), Zero<Float>());
            ring.placement.anchor = Anchor::Bottom;
            form.operands.push_back(ring);
            auto& holes = form.cutouts.front();
            holes.count = {3, 2, 1};
            holes.spacing = Float3(static_cast<Float>(0.6), static_cast<Float>(0.1), Zero<Float>());
            holes.material = MaterialModel{};
            holes.material->type = MaterialType::Plastic;
            holes.material->roughness = static_cast<Float>(0.4);
            FormOperandModel bite{FormModel::of(FormKind::CSG), {}};
            bite.placement.scale = Float3(static_cast<Float>(0.2));
            form.cutouts.push_back(bite);
            FormOperandModel bunny{FormModel::of(FormKind::Mesh), {}};
            bunny.form.mesh = "bunny_low";
            bunny.form.fit = static_cast<Float>(0.3);
            bunny.placement.translation = Float3(Half<Float>(), Zero<Float>(), Half<Float>());
            form.cutouts.push_back(bunny);
        });
        return forms;
    }
}
