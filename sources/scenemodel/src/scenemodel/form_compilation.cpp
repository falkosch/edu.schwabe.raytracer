#include "scenemodel/form_compilation.h"
#include "../stdafx.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Wedge.h>

namespace scenemodel
{
    using namespace raytracer;

    namespace
    {
        // The smallest radius and side of a form that needs one
        constexpr auto MinExtent = static_cast<Float>(1e-3);

        // A cone's two radii, of which one may be 0
        [[nodiscard]] Float bottomRadiusOf(const FormModel& model) noexcept
        {
            return max(model.bottomRadius, model.topRadius > Zero<Float>() ? Zero<Float>() : MinExtent);
        }

        [[nodiscard]] Float tubeRadiusOf(const FormModel& model, const Float maximum) noexcept
        {
            return clamp(model.tubeRadius, MinExtent, maximum);
        }

        [[nodiscard]] std::unique_ptr<Form> compilePyramid(const FormModel& model)
        {
            const auto top = max(Half<Float2>() * model.topSize, Zero<Float2>());
            const auto bottom = max(Half<Float2>() * model.bottomSize, Zero<Float2>());
            // a side that is 0 at both ends gets some at the bottom
            return std::make_unique<TruncatedPyramid>(
                select(top > Zero<Float2>(), bottom, max(bottom, Float2(MinExtent))), top
            );
        }
    }

    std::unique_ptr<Form> compileForm(const FormModel& model)
    {
        switch (model.kind)
        {
        case FormKind::Sphere:
            return std::make_unique<Sphere>();
        case FormKind::Box:
            return std::make_unique<Box>(model.boxMapping);
        case FormKind::Plane:
            return std::make_unique<Plane>();
        case FormKind::Disc:
            return std::make_unique<Disc>();
        case FormKind::Cylinder:
            return std::make_unique<CappedCone>(One<Float>(), One<Float>());
        case FormKind::Cone:
            return std::make_unique<CappedCone>(bottomRadiusOf(model), max(model.topRadius, Zero<Float>()));
        case FormKind::Capsule:
            {
                const auto radius = clamp(model.radius, MinExtent, One<Float>());
                return std::make_unique<RoundCone>(radius, radius);
            }
        case FormKind::RoundCone:
            return std::make_unique<RoundCone>(
                min(bottomRadiusOf(model), One<Float>()), clamp(model.topRadius, Zero<Float>(), One<Float>())
            );
        case FormKind::RoundBox:
            {
                const auto halfExtents = max(Half<Float3>() * model.size, Float3(MinExtent));
                return std::make_unique<RoundBox>(halfExtents, clamp(model.rounding, Zero<Float>(), min(halfExtents)));
            }
        case FormKind::RoundedCylinder:
            {
                const auto radius = max(model.radius, MinExtent);
                return std::make_unique<RoundedCylinder>(
                    radius, clamp(model.rounding, Zero<Float>(), min(radius, One<Float>()))
                );
            }
        case FormKind::Torus:
            return std::make_unique<Torus>(tubeRadiusOf(model, Half<Float>()));
        case FormKind::CappedTorus:
            return std::make_unique<CappedTorus>(
                tubeRadiusOf(model, Half<Float>()),
                clamp(model.angle, Zero<Float>(), static_cast<Float>(360)) * Pi<Float>() / static_cast<Float>(360)
            );
        case FormKind::Link:
            {
                const auto halfWidth =
                    clamp(Half<Float>() * model.width, static_cast<Float>(4) * MinExtent, One<Float>());
                return std::make_unique<Link>(halfWidth, tubeRadiusOf(model, Half<Float>() * halfWidth));
            }
        case FormKind::Pyramid:
            return compilePyramid(model);
        case FormKind::Wedge:
            return std::make_unique<Wedge>();
        case FormKind::TriangularPrism:
            return std::make_unique<TriangularPrism>();
        case FormKind::HexagonalPrism:
            return std::make_unique<HexagonalPrism>();
        case FormKind::Octahedron:
            return std::make_unique<Octahedron>();
        case FormKind::QuarticSphere:
            return std::make_unique<QuarticSphere>();
        case FormKind::Goursat:
            return std::make_unique<Goursat>(
                clamp(model.hollowness, Float{Goursat::MinHollowness}, Float{Goursat::MaxHollowness})
            );
        case FormKind::Mesh:
            break;
        }
        return nullptr;
    }
}
