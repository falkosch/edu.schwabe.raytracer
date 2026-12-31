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

        // One that is the same everywhere
        [[nodiscard]] std::optional<Float4> constantOf(const ObjectShader::MaterialShader& shader) noexcept
        {
            using Constant = ConstShader<ObjectShader, FacetIntersection, Float4>;
            const auto* const constant = dynamic_cast<const Constant*>(&shader);
            return constant ? std::optional(zeroW(constant->getConstant())) : std::nullopt;
        }

        // Its mean over a part of the object's surface: at the middles of facets evenly through its list, by their
        // areas, each as a ray from close before it finds it on the object
        [[nodiscard]] Float4 meanEmittance(
            const SceneObject& object, const ObjectShader::MaterialShader& shader, const Mesh& part,
            const UInt_32 material
        )
        {
            if (const auto constant = constantOf(shader))
            {
                return *constant;
            }
            constexpr auto Third = static_cast<Float>(1.0 / 3.0);
            constexpr auto Close = static_cast<Float>(0.05);
            const auto facets = part.getFacets();
            const auto matrix = transformMatrix(object.getTransform());
            const auto step = max(facets.size() / EmittanceRays, One<ASizeT>());
            auto sum = Zero<Float4>();
            auto areas = Zero<Float>();
            for (auto index = Zero<ASizeT>(); index < facets.size(); index += step)
            {
                const auto& facet = facets[index];
                const auto corner = matrix * oneW(facet.v0);
                const auto first = zeroW(matrix * oneW(facet.v1) - corner);
                const auto second = zeroW(matrix * oneW(facet.v2) - corner);
                const auto normal = cross3(first, second);
                const auto doubleArea = length3(normal);
                if (!(doubleArea > Zero<Float>()))
                {
                    continue;
                }
                const auto unit = normal / Float4(doubleArea);
                const auto middle = corner + (first + second) * Float4(Third);
                const auto ray = RayCast(
                    Ray(oneW(middle + unit * Float4(Close * vectorization::sqrt(doubleArea))), -unit),
                    cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), Infinity<Float>()
                );
                FacetIntersection hit{};
                if (object.findNearestIntersection(ray, nullptr, hit) < Infinity<Float>() && hit.material == material)
                {
                    sum += max(shader.sample(object, hit), Zero<Float4>()) * Float4(doubleArea);
                    areas += doubleArea;
                }
            }
            return areas > Zero<Float>() ? zeroW(sum / Float4(areas)) : Zero<Float4>();
        }

        // Its mean over what shows of the object from all around
        [[nodiscard]] Float4
        meanEmittance(const SceneObject& object, const ObjectShader::MaterialShader& shader) noexcept
        {
            if (const auto constant = constantOf(shader))
            {
                return *constant;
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

        // An emittance as a light's: its mean colour's, or a spectrum's, which the colour multiplies unless it stands
        // alone; false for none
        [[nodiscard]] bool takeEmittance(
            const Float4& color, const ObjectShader::ChannelSpectrum& spectrum,
            const SceneShader::ColorSpectra& spectra, LightInfo& glow
        ) noexcept
        {
            const auto peak = max3(color);
            if (!(peak > Zero<Float>()) || !(peak < std::numeric_limits<Float>::infinity()))
            {
                return false;
            }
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

        [[nodiscard]] bool isSame(const MFloat4x4& one, const MFloat4x4& other) noexcept
        {
            return allTrue(one.row0 == other.row0) && allTrue(one.row1 == other.row1)
                && allTrue(one.row2 == other.row2);
        }

        // The form light of the form, or of the part of it that names the material, with the matrix, among those from
        // before; else a new one, or none for a form that is no light's shape
        [[nodiscard]] std::shared_ptr<const FormLightGeometry> formLightOf(
            std::shared_ptr<const Form> form, const Form* const whole, const UInt_32 material, const MFloat4x4& model,
            const SceneShader::GlowList& previous
        )
        {
            for (const auto& before : previous)
            {
                if (before->form && before->form->whole == whole && before->form->material == material
                    && (whole || before->form->form == form) && isSame(before->form->model, model))
                {
                    return {before, &*before->form};
                }
            }
            auto geometry = FormLightGeometry::of(std::move(form), model);
            if (!geometry)
            {
                return nullptr;
            }
            geometry->whole = whole;
            geometry->material = material;
            return std::make_shared<const FormLightGeometry>(std::move(*geometry));
        }
    }

    SceneShader::GlowList objectGlows(
        const SceneObject& object, const SceneShader::ColorSpectra& spectra, const SceneShader::GlowList& previous,
        FormParts& parts
    )
    {
        SceneShader::GlowList glows;
        const auto* const form = object.getForm();
        if (!form || form->isInfinite() || object.isLightEmitter() || !object.getEmittanceShader())
        {
            return glows;
        }
        auto transform = object.getTransform();
        const auto position = convert<Float4>(transform.translation, One<Float>());
        transform.translation = Float3();
        const auto model = transformMatrix(transform);
        const auto add = [&](LightInfo glow, const std::shared_ptr<const FormLightGeometry>& shape)
        {
            if (shape && shape->emittingArea > Zero<Float>())
            {
                glow.position = position;
                glow.form = *shape;
                glows.push_back(std::make_shared<const LightInfo>(std::move(glow)));
            }
        };

        const auto& materials = object.getOperandMaterials();
        if (!materials.empty())
        {
            for (auto material = Zero<UInt_32>(); material <= materials.size(); ++material)
            {
                const auto& shader = material == Zero<UInt_32>() ? *object.getEmittanceShader()
                                                                : *materials[material - One<UInt_32>()].emittance;
                const auto& spectrum = material == Zero<UInt_32>()
                                           ? object.getEmittanceSpectrum()
                                           : materials[material - One<UInt_32>()].emittanceSpectrum;
                // (most are dark, and need no part)
                if (const auto constant = constantOf(shader); constant && !anyTrue3(*constant > Zero<Float4>()))
                {
                    continue;
                }
                const auto part = formPart(*form, material, parts);
                if (LightInfo glow;
                    part && takeEmittance(meanEmittance(object, shader, *part, material), spectrum, spectra, glow))
                {
                    add(std::move(glow), formLightOf(part, form, material, model, previous));
                }
            }
            return glows;
        }

        LightInfo glow;
        if (!takeEmittance(
            meanEmittance(object, *object.getEmittanceShader()), object.getEmittanceSpectrum(), spectra, glow
        ))
        {
            return glows;
        }
        // (the object owns the form or borrows it)
        const auto shared = std::shared_ptr<const Form>(std::shared_ptr<const Form>(), form);
        add(glow, formLightOf(shared, nullptr, Zero<UInt_32>(), model, previous));
        const auto* const convex = !glows.empty() ? glows.front()->form->convex() : nullptr;
        if (convex && convex->oneSided)
        {
            // the back: half a turn about x
            transform.rotation = Float3();
            transform.scale = Float3(One<Float>(), NegativeOne<Float>(), NegativeOne<Float>());
            add(
                glow,
                formLightOf(shared, nullptr, Zero<UInt_32>(), model * transformMatrix(transform), previous)
            );
        }
        return glows;
    }

    SceneShader::GlowList objectGlows(
        const SceneObject& object, const SceneShader::ColorSpectra& spectra, const SceneShader::GlowList& previous
    )
    {
        FormParts parts;
        return objectGlows(object, spectra, previous, parts);
    }
}
