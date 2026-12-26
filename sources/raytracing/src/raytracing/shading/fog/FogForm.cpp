#include "raytracing/shading/fog/FogForm.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/Form.h"
#include "raytracing/geometry/forms/SpanList.h"
#include "raytracing/shading/fog/FogVolumeLanes.h"
#include "raytracing/shading/fog/FormDepth.h"

namespace raytracer
{
    namespace
    {
        // How often a ray looks on beyond the spans that the form's list could hold (16 each time)
        constexpr ASizeT MaxLooks = 64;

        // How much larger than the form's bounds its box is: a ray must not miss the form by the box's rounding
        constexpr auto BoxMargin = static_cast<Float>(1.0001);
    }

    FogForm::FogForm(const FogVolume& volume) noexcept : form(volume.form), center(volume.center)
    {
        // the rows of the transpose are the volume's axes
        const auto axes = transpose(volume.orientation);
        toForm = MFloat4x4(
            axes.row0 / xxxx(volume.halfExtents), axes.row1 / yyyy(volume.halfExtents),
            axes.row2 / zzzz(volume.halfExtents), OneW<Float4>()
        );
        if (volume.isSoftEdged())
        {
            depth = volume.formDepth;
            edgeRate = One<Float>() / volume.softness;
        }
    }

    Float8 FogForm::edgeShares(const Float3x8& points) const noexcept
    {
        const auto offsets = points - Float3x8(convert<Float3>(center));
        const auto inForm = Float3x8(
            dot(offsets, Float3x8(convert<Float3>(toForm.row0))), dot(offsets, Float3x8(convert<Float3>(toForm.row1))),
            dot(offsets, Float3x8(convert<Float3>(toForm.row2)))
        );
        return FogVolumeLanes::softEdge(depth->at(inForm) * Float8(edgeRate));
    }

    FogVolume FogForm::boxOf(const FogVolume& volume) const noexcept
    {
        auto box = volume;
        // (the form's own soft edge is edgeShares')
        box.softness = Zero<Float>();
        if (form->isInfinite())
        {
            box.shape = FogShape::Everywhere;
            return box;
        }
        const auto bounding = form->getBounding();
        box.shape = FogShape::Box;
        box.center = oneW(
            volume.center + volume.orientation * zeroW(primitives::center(bounding) * volume.halfExtents)
        );
        box.halfExtents = zeroW(extents(bounding) * Float4(Half<Float>() * BoxMargin) * volume.halfExtents);
        return box;
    }

    void FogForm::cross(const Ray& ray, const Float reach, FogSpans& spansOut) const noexcept
    {
        const auto origin = toForm * zeroW(ray.origin - center);
        // (of any length: the distances stay the ray's)
        const auto direction = zeroW(toForm * zeroW(ray.direction));
        auto begin = Zero<Float>();
        for (auto look = Zero<ASizeT>(); look < MaxLooks; ++look)
        {
            SpanList spans;
            form->findSpans(
                RayCast(
                    Ray(oneW(origin + direction * Float4(begin)), direction), cullingOrientationToMask(Zero<Int>()),
                    Zero<Size2>(), reach - begin
                ),
                spans
            );
            for (const auto& span : spans)
            {
                const auto from = max(span.entry.distance, Zero<Float>());
                const auto to = min(span.exit.distance, spans.knownUntil);
                if (from < to && begin + from < reach)
                {
                    spansOut.add(begin + from, min(begin + to, reach));
                }
            }
            // a branch: few rays cross a form so often. The next look takes what goes on from there as a part of its
            // own
            if (!(spans.knownUntil < reach - begin) || !(spans.knownUntil > Zero<Float>()))
            {
                return;
            }
            begin += spans.knownUntil;
        }
    }
}
