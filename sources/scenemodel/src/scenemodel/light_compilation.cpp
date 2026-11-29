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

        Float4 toFloat4(const Vector3& values)
        {
            return Float4(values[0], values[1], values[2], Zero<Float>());
        }

        Float4 position(const Vector3& values)
        {
            return Float4(values[0], values[1], values[2], One<Float>());
        }
    }

    Vector3 unitLuminanceColor(const Color& color)
    {
        const auto rgb = toLinearSRGB(color);
        const auto y = luminance(rgb);
        if (!(y > Zero<Float>()))
        {
            return {Zero<Float>(), Zero<Float>(), Zero<Float>()};
        }
        return {rgb[0] / y, rgb[1] / y, rgb[2] / y};
    }

    Float emittingArea(const Vector3& size, const UInt_32 emittingFaces)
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
            info = raytracer::LightInfo::blackbody(std::clamp(light.color.values[0], MinKelvin, MaxKelvin), emitted);
            break;
        case ColorSpace::D65:
            info = raytracer::LightInfo::d65(emitted);
            break;
        case ColorSpace::IlluminantA:
            info = raytracer::LightInfo::illuminantA(emitted);
            break;
        default:
            info.emittance = raytracer::RGBS(toFloat4(unitLuminanceColor(light.color)) * Float4(emitted));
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
            info.halfExtents = Float4(
                std::max(light.size[0], Zero<Float>()) * Half<Float>(),
                std::max(light.size[1], Zero<Float>()) * Half<Float>(),
                std::max(light.size[2], Zero<Float>()) * Half<Float>(), Zero<Float>()
            );
            // the rotation in the order ObjectGeometry applies it to the light's glowing box
            info.orientation = rotate(
                rotate(
                    rotate(Identity<MFloat4x4>(), light.rotation[2], OneZ<Float4>()), light.rotation[1], OneY<Float4>()
                ),
                light.rotation[0], OneX<Float4>()
            );
            info.emittingFaces = light.emittingFaces & LightModel::AllFaces;
            break;
        case LightType::Directional:
            {
                const auto direction = toFloat4(light.direction);
                info.direction = anyTrue3(direction != Zero<Float4>()) ? normalize3(direction) : OneY<Float4>();
                info.angularRadius = std::max(light.angularRadius, Zero<Float>()) * Pi<Float>() / Float{180.f};
                break;
            }
        }
        return info;
    }

    Float4 emitterRadiance(const LightModel& light)
    {
        const auto color = toFloat4(unitLuminanceColor(light.color));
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
        return toFloat4(unitLuminanceColor(ambient.color)) * Float4(std::max(ambient.brightness, Zero<Float>()));
    }
}
