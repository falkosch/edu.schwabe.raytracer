#include "scenemodel/light_compilation.h"
#include "../stdafx.h"

#include "scenemodel/color_conversion.h"

#include <algorithm>

namespace scenemodel
{
    namespace
    {
        static_assert(LightModel::AllFaces == raytracer::LightInfo::AllFaces);
        static_assert(LightModel::faceBit(1, false) == raytracer::LightInfo::faceBit(1, false));

        // The point at the position: w is 1
        Float4 position(const Float3& values)
        {
            return convert<Float4>(values, One<Float>());
        }
    }

    Float3 unitLuminanceColor(const Color& color)
    {
        const auto rgb = toLinearSRGB(color);
        const auto y = luminance(rgb);
        if (!(y > Zero<Float>()))
        {
            return Zero<Float3>();
        }
        return rgb / y;
    }

    Float emittingArea(const Float3& size, const UInt_32 emittingFaces)
    {
        auto area = Zero<Float>();
        for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
        {
            const auto faceArea = std::max(size[(axis + 1) % 3], Zero<Float>())
                * std::max(size[(axis + 2) % 3], Zero<Float>());
            for (const auto positive : {false, true})
            {
                if ((emittingFaces & LightModel::faceBit(axis, positive)) != 0u)
                {
                    area += faceArea;
                }
            }
        }
        return area;
    }

    Float emittedLuminance(const LightModel& light)
    {
        const auto brightness = std::max(light.brightness, Zero<Float>());
        if (light.type == LightType::Box)
        {
            const auto area = emittingArea(light.size, light.emittingFaces);
            return area > Zero<Float>() ? Pi<Float>() * brightness * Float{4.f} / area : Zero<Float>();
        }
        return Pi<Float>() * brightness;
    }

    raytracer::LightInfo compileLight(const LightModel& light)
    {
        const auto emitted = emittedLuminance(light);
        raytracer::LightInfo info;
        switch (light.color.space)
        {
        case ColorSpace::Blackbody:
            info = raytracer::LightInfo::blackbody(std::clamp(x(light.color.values), MinKelvin, MaxKelvin), emitted);
            break;
        case ColorSpace::D65:
            info = raytracer::LightInfo::d65(emitted);
            break;
        case ColorSpace::IlluminantA:
            info = raytracer::LightInfo::illuminantA(emitted);
            break;
        default:
            info.emittance = raytracer::RGBS(convert<Float4>(unitLuminanceColor(light.color)) * Float4(emitted));
            break;
        }

        switch (light.type)
        {
        case LightType::Point:
            info.position = position(light.position);
            break;
        case LightType::Sphere:
            info.position = position(light.position);
            info.radius = std::max(light.radius, Zero<Float>());
            break;
        case LightType::Box:
            info.position = position(light.position);
            info.halfExtents = convert<Float4>(max(light.size, Zero<Float3>()) * Half<Float3>());
            // the rotation in the order ObjectGeometry applies it to the light's glowing box
            info.orientation = rotate(
                rotate(
                    rotate(Identity<MFloat4x4>(), z(light.rotation), OneZ<Float4>()), y(light.rotation),
                    OneY<Float4>()
                ),
                x(light.rotation), OneX<Float4>()
            );
            info.emittingFaces = light.emittingFaces & LightModel::AllFaces;
            break;
        case LightType::Directional:
            {
                info.direction = anyTrue3(light.direction != Zero<Float3>())
                                     ? convert<Float4>(normalize(light.direction))
                                     : OneY<Float4>();
                info.angularRadius = std::max(light.angularRadius, Zero<Float>()) * Pi<Float>() / Float{180.f};
                break;
            }
        }
        return info;
    }

    Float4 emitterRadiance(const LightModel& light)
    {
        const auto color = convert<Float4>(unitLuminanceColor(light.color));
        switch (light.type)
        {
        case LightType::Sphere:
            {
                // the light's intensity spread over the sphere's cross section
                const auto crossSection = Pi<Float>() * light.radius * light.radius;
                return crossSection > Zero<Float>() ? color * Float4(emittedLuminance(light) / crossSection)
                                                    : Zero<Float4>();
            }
        case LightType::Box: return color * Float4(emittedLuminance(light));
        default: return Zero<Float4>();
        }
    }

    Float4 ambientRadiance(const AmbientLightModel& ambient)
    {
        return convert<Float4>(unitLuminanceColor(ambient.color)) * Float4(std::max(ambient.brightness, Zero<Float>()));
    }
}
