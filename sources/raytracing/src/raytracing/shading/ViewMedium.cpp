#include "raytracing/shading/ViewMedium.h"
#include "../../stdafx.h"

#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/RayMedia.h"
#include "raytracing/shading/Raytrace.h"
#include "raytracing/shading/SceneShader.h"
#include "raytracing/shading/beer_lambert_transmittance.h"

#include <algorithm>
#include <cassert>
#include <limits>

namespace raytracer
{
    ViewMedium ViewMedium::around(const SceneShader& scene, const Float4& point) noexcept
    {
        ViewMedium medium;
        auto nearest = std::numeric_limits<Float>::max();
        const auto look = [&](const GeometryNode* const node)
        {
            // (every node of a scene's tree is a scene's object: no checked cast per object and frame)
            assert(dynamic_cast<const SceneObject*>(node));
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            const auto& object = *static_cast<const SceneObject*>(node);
            if (!object.mayTransmit() || !object.isFilled())
            {
                return;
            }
            FacetIntersection hit;
            const auto distance = object.findNearestIntersection(
                RayCast(Ray(point, OneY<Float4>()), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), nearest),
                nullptr, hit
            );
            if (distance < nearest && y(hit.surfaceNormal) > Zero<Float>())
            {
                nearest = distance;
                medium.object = &object;
            }
        };
        std::ranges::for_each(scene.getFiniteObjects(), look);
        std::ranges::for_each(scene.getInfiniteObjects(), look);
        return medium;
    }

    const ObjectShader* ViewMedium::getObject() const noexcept
    {
        return object;
    }

    Float4::VectorBoolType ViewMedium::cullingMask(const Int cullingOrientation) const noexcept
    {
        return cullingOrientationToMask(object ? One<Int>() : cullingOrientation);
    }

    void ViewMedium::enter(Raytrace& raytrace, RayMedia& media) const noexcept
    {
        if (!object || !frontfaceCulled(raytrace.rayCast))
        {
            return;
        }
        RayMedium medium;
        medium.id = reinterpret_cast<ASizeT>(static_cast<const ObjectGeometry*>(object));
        medium.index = y(object->sampleRefractionEta(FacetIntersection()));
        medium.indices = spectral::SpectralVector(medium.index);
        medium.absorptionLengths = object->absorptionLengthsAt(FacetIntersection(), *raytrace.spectralContext).data;
        media = RayMedia();
        media.enter(medium);
        raytrace.inMedia(&media);
    }

    spectral::SpectralVector
    ViewMedium::passing(const Float distance, const SpectralContext& spectralContext) const noexcept
    {
        return object ? beerLambertTransmittance(
                            spectral::SpectralVector(distance),
                            object->absorptionLengthsAt(FacetIntersection(), spectralContext).data
                        )
                      : One<spectral::SpectralVector>();
    }
}
