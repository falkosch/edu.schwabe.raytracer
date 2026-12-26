#include "raytracing/scene/object_glows.h"
#include "../../stdafx.h"

#include "raytracing/common/spread_direction.h"
#include "raytracing/geometry/transform_matrix.h"
#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/shaders/ConstShader.h"

#include <shading/sampling.h>
#include <shading/tangent_frame.h>

#include <algorithm>
#include <limits>

namespace raytracer
{
    namespace
    {
        // The rays that find a varying emittance's mean
        constexpr ASizeT EmittanceRays = 512;

        [[nodiscard]] Float4 meanEmittance(const SceneObject& object) noexcept
        {
            const auto& shader = *object.getEmittanceShader();
            using Constant = ConstShader<ObjectShader, FacetIntersection, Float4>;
            if (const auto* const constant = dynamic_cast<const Constant*>(&shader))
            {
                return zeroW(constant->getConstant());
            }
            // lines through a ball around the object, even in all directions: what shows of it from all around
            const auto bounding = object.getForm()->getBounding();
            const auto matrix = transformMatrix(object.getTransform());
            const auto middle = matrix * oneW(center(bounding));
            const auto half = halfLengths(bounding);
            const auto radius = length3(matrix * (half * OneX<Float4>())) + length3(matrix * (half * OneY<Float4>()))
                + length3(matrix * (half * OneZ<Float4>()));
            const auto offset = sequenceOffset2D(Zero<UInt_32>());
            auto sum = Zero<Float4>();
            auto hits = Zero<Float>();
            for (auto line = Zero<ASizeT>(); line < EmittanceRays; ++line)
            {
                const auto direction = spreadDirection(line, EmittanceRays);
                const auto place = sequencePoint2D(offset, line);
                Float4 sines, cosines;
                sincos(yyyy(place) * Float4(Two<Float>() * Pi<Float>()), sines, cosines);
                const auto around = Float4(radius * vectorization::sqrt(x(place)))
                    * blend<false, true, false, false>(cosines, sines);
                const auto start = blend<false, false, true, true>(around, zeroW(Float4(-radius)));
                const auto ray = RayCast(
                    Ray(oneW(middle + start * tangentFrame(direction)), direction),
                    cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), Infinity<Float>()
                );
                FacetIntersection hit{};
                if (object.findNearestIntersection(ray, nullptr, hit) < Infinity<Float>())
                {
                    sum += max(shader.sample(object, hit), Zero<Float4>());
                    hits += One<Float>();
                }
            }
            return hits > Zero<Float>() ? zeroW(sum / Float4(hits)) : Zero<Float4>();
        }

        // The object's emittance as a light's: a colour's, or a spectrum's, which the colour multiplies unless it
        // stands alone; false for none
        [[nodiscard]] bool
        takeEmittance(const SceneObject& object, const SceneShader::ColorSpectra& spectra, LightInfo& glow) noexcept
        {
            const auto color = meanEmittance(object);
            const auto peak = max3(color);
            if (!(peak > Zero<Float>()) || !(peak < std::numeric_limits<Float>::infinity()))
            {
                return false;
            }
            const auto& spectrum = object.getEmittanceSpectrum();
            if (spectrum.index == ObjectShader::ChannelSpectrum::None || spectrum.index >= spectra.size())
            {
                glow.kind = EmitterKind::RGB;
                glow.emittance = RGBS(color);
                return true;
            }
            glow.kind = EmitterKind::Banded;
            glow.bands = spectra[spectrum.index];
            glow.intensity = spectrum.scale;
            if (!spectrum.alone)
            {
                glow.intensity *= peak;
                glow.gel = color / Float4(peak);
            }
            return glow.intensity > Zero<Float>();
        }

        // Whether the form light is that of the form with the matrix
        [[nodiscard]] bool
        isOf(const FormLightGeometry& geometry, const Form* const form, const MFloat4x4& model) noexcept
        {
            return geometry.form.get() == form && allTrue(geometry.model.row0 == model.row0)
                && allTrue(geometry.model.row1 == model.row1) && allTrue(geometry.model.row2 == model.row2);
        }
    }

    SceneShader::GlowList objectGlows(
        const SceneObject& object, const SceneShader::ColorSpectra& spectra, const SceneShader::GlowList& previous
    )
    {
        SceneShader::GlowList glows;
        const auto* const form = object.getForm();
        LightInfo glow;
        if (!form || form->isInfinite() || object.isLightEmitter() || !object.getOperandMaterials().empty()
            || !object.getEmittanceShader() || !takeEmittance(object, spectra, glow))
        {
            return glows;
        }
        auto transform = object.getTransform();
        glow.position = convert<Float4>(transform.translation, One<Float>());
        transform.translation = Float3();
        const auto model = transformMatrix(transform);
        const auto addSide = [&](const MFloat4x4& matrix)
        {
            auto side = std::make_shared<LightInfo>(glow);
            const auto kept = std::ranges::find_if(
                previous, [&](const auto& before) { return before->form && isOf(*before->form, form, matrix); }
            );
            side->form = kept != previous.end()
                ? (*kept)->form
                // (the object owns the form or borrows it)
                : FormLightGeometry::of(std::shared_ptr<const Form>(std::shared_ptr<const Form>(), form), matrix);
            if (side->form && side->form->emittingArea > Zero<Float>())
            {
                glows.push_back(std::move(side));
            }
        };
        addSide(model);
        const auto* const convex = !glows.empty() ? glows.front()->form->convex() : nullptr;
        if (convex && convex->oneSided)
        {
            // the back: half a turn about x
            transform.rotation = Float3();
            transform.scale = Float3(One<Float>(), NegativeOne<Float>(), NegativeOne<Float>());
            addSide(model * transformMatrix(transform));
        }
        return glows;
    }
}
