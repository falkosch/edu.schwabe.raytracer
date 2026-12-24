#include "scenemodel/mesh_materials.h"
#include "../stdafx.h"

#include <algorithm>
#include <cmath>

namespace scenemodel
{
    namespace
    {
        // The largest channel of a colour
        [[nodiscard]] Float largestChannel(const Float3& color) noexcept
        {
            return std::max({x(color), y(color), z(color)});
        }

        [[nodiscard]] ChannelModel meshImage(
            const std::string& written, const bool linear,
            const raytracer::ImageChannel imageChannel = raytracer::ImageChannel::All
        )
        {
            auto channel = ChannelModel::image(meshTextureName(written));
            channel.linear = linear;
            // a colour's channels, not the alpha an image of the scene doesn't keep
            channel.imageChannel = imageChannel == raytracer::ImageChannel::Red
                    || imageChannel == raytracer::ImageChannel::Green || imageChannel == raytracer::ImageChannel::Blue
                                       ? imageChannel
                                       : raytracer::ImageChannel::All;
            return channel;
        }
    }

    std::string meshTextureName(const std::string& written)
    {
        return written.substr(written.find_last_of("/\\") + 1);
    }

    MaterialModel materialOfMesh(const raytracer::MeshMaterial& material)
    {
        MaterialModel model;
        model.color = Color::linearSRGB(x(material.diffuse), y(material.diffuse), z(material.diffuse));
        model.roughness =
            material.roughness
                ? std::clamp(*material.roughness, Zero<Float>(), One<Float>())
                : material.shininess
                      ? One<Float>()
                            - std::sqrt(
                                std::clamp(*material.shininess / static_cast<Float>(1000), Zero<Float>(), One<Float>())
                            )
                      : Half<Float>();
        if (!material.roughnessTexture.empty())
        {
            model.channelOverride(MaterialChannel::Roughness) = meshImage(material.roughnessTexture, true, material.roughnessChannel);
        }
        const auto ior = material.ior && *material.ior > One<Float>() ? *material.ior : static_cast<Float>(1.5);
        const auto emitted = largestChannel(material.emission);
        const auto transmits = material.opacity < One<Float>() || material.illumination == 4
            || material.illumination == 6 || material.illumination == 7 || material.illumination == 9;

        if (emitted > Zero<Float>() || !material.emissionTexture.empty())
        {
            model.type = MaterialType::Emissive;
            if (emitted > Zero<Float>())
            {
                const auto unit = material.emission / Float3{emitted, emitted, emitted};
                model.color = Color::linearSRGB(x(unit), y(unit), z(unit));
                model.brightness = emitted;
            }
            if (!material.emissionTexture.empty())
            {
                model.channelOverride(MaterialChannel::Emittance) = meshImage(material.emissionTexture, false);
            }
        }
        else if (transmits)
        {
            model.type = MaterialType::Dielectric;
            model.ior = ior;
        }
        else if (material.metallic && *material.metallic >= Half<Float>())
        {
            model.type = MaterialType::Metal;
            if (!material.diffuseTexture.empty())
            {
                model.channelOverride(MaterialChannel::Specular) = meshImage(material.diffuseTexture, false);
            }
        }
        else
        {
            const auto coated =
                largestChannel(material.specular) > Zero<Float>() || material.shininess || material.roughness;
            model.type = coated ? MaterialType::Plastic : MaterialType::Matte;
            const auto amplitude = (ior - One<Float>()) / (ior + One<Float>());
            model.specular = amplitude * amplitude;
            if (!material.diffuseTexture.empty())
            {
                model.channelOverride(MaterialChannel::Diffusion) = meshImage(material.diffuseTexture, false);
            }
        }
        return model;
    }

    std::vector<MeshMaterialModel>
    meshMaterials(const raytracer::Mesh& mesh, const std::vector<MeshMaterialModel>& replacements)
    {
        std::vector<MeshMaterialModel> materials;
        materials.reserve(mesh.getMaterials().size());
        for (const auto& material : mesh.getMaterials())
        {
            const auto replaced = std::ranges::find(replacements, material.name, &MeshMaterialModel::name);
            materials.push_back(
                replaced != replacements.end() ? *replaced : MeshMaterialModel{material.name, materialOfMesh(material)}
            );
        }
        return materials;
    }
}
