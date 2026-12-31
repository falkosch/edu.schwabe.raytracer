#include "scenemodel/mesh_materials.h"
#include "../stdafx.h"

#include <raytracing/geometry/forms/meshes/gltf/GltfImageName.h>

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

        // A linear colour as a channel's constant
        [[nodiscard]] Color colorOf(const Float3& rgb) noexcept
        {
            return Color::linearSRGB(x(rgb), y(rgb), z(rgb));
        }

        // The product of a glTF material's images and its factor, which counts where it isn't 1
        [[nodiscard]] ChannelModel timesFactor(std::vector<ChannelModel> images, const Float3& factor)
        {
            if (!allTrue(factor == One<Float3>()))
            {
                images.push_back(ChannelModel::constant(colorOf(factor)));
            }
            return images.size() == One<ASizeT>() ? images.front() : ChannelModel::product(std::move(images));
        }

        // A material of a glTF file: its metallic-roughness model as a plastic of a metalness, or as a metal alone
        [[nodiscard]] MaterialModel materialOfGltf(const raytracer::MeshMaterial& material)
        {
            MaterialModel model;
            model.color = colorOf(material.diffuse);
            const auto roughness = std::clamp(material.roughness.value_or(One<Float>()), Zero<Float>(), One<Float>());
            const auto metallic = std::clamp(material.metallic.value_or(One<Float>()), Zero<Float>(), One<Float>());
            const auto ior = max(material.ior.value_or(static_cast<Float>(1.5)), One<Float>());
            // the GGX alpha is the roughness squared
            model.roughness = roughness * roughness;
            if (!material.roughnessTexture.empty())
            {
                const auto image = meshImage(material.roughnessTexture, true, material.roughnessChannel);
                model.channelOverride(MaterialChannel::Roughness) =
                    timesFactor({image, image}, Float3(model.roughness));
            }

            auto surface = MaterialChannel::Diffusion;
            if (material.opacity < One<Float>())
            {
                model.type = MaterialType::Dielectric;
                model.ior = ior;
            }
            else if (material.metallicTexture.empty() && metallic >= One<Float>())
            {
                model.type = MaterialType::Metal;
                surface = MaterialChannel::Specular;
            }
            else
            {
                model.type = MaterialType::Plastic;
                const auto amplitude = (ior - One<Float>()) / (ior + One<Float>());
                model.specular = amplitude * amplitude;
                model.metalness = metallic;
                if (!material.metallicTexture.empty())
                {
                    model.channelOverride(MaterialChannel::Metalness) = timesFactor(
                        {meshImage(material.metallicTexture, true, material.metallicChannel)}, Float3(metallic)
                    );
                }
            }
            if (!material.diffuseTexture.empty() && model.type != MaterialType::Dielectric)
            {
                model.channelOverride(surface) =
                    timesFactor({meshImage(material.diffuseTexture, false)}, material.diffuse);
            }
            if (largestChannel(material.emission) > Zero<Float>())
            {
                model.channelOverride(MaterialChannel::Emittance) =
                    material.emissionTexture.empty()
                        ? ChannelModel::constant(colorOf(material.emission))
                        : timesFactor({meshImage(material.emissionTexture, false)}, material.emission);
            }
            return model;
        }
    }

    std::string meshTextureName(const std::string& written)
    {
        return raytracer::GltfImageName::of(written) ? written : written.substr(written.find_last_of("/\\") + 1);
    }

    MaterialModel materialOfMesh(const raytracer::MeshMaterial& material)
    {
        if (material.gltf)
        {
            return materialOfGltf(material);
        }
        MaterialModel model;
        model.color = colorOf(material.diffuse);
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
            model.channelOverride(MaterialChannel::Roughness) =
                meshImage(material.roughnessTexture, true, material.roughnessChannel);
        }
        const auto ior = material.ior && *material.ior > One<Float>() ? *material.ior : static_cast<Float>(1.5);
        const auto metallic = std::clamp(material.metallic.value_or(Zero<Float>()), Zero<Float>(), One<Float>());
        const auto emitted = largestChannel(material.emission);
        const auto transmits = material.opacity < One<Float>() || material.illumination == 4
            || material.illumination == 6 || material.illumination == 7 || material.illumination == 9;

        if (emitted > Zero<Float>() || !material.emissionTexture.empty())
        {
            model.type = MaterialType::Emissive;
            if (emitted > Zero<Float>())
            {
                const auto unit = material.emission / Float3{emitted, emitted, emitted};
                model.color = colorOf(unit);
                model.brightness = emitted;
            }
            if (!material.emissionTexture.empty())
            {
                model.channelOverride(MaterialChannel::Emittance) = meshImage(material.emissionTexture, false);
            }
        }
        else if (material.translucency > Zero<Float>())
        {
            model.type = MaterialType::Translucent;
            model.translucency = min(material.translucency, One<Float>());
        }
        else if (transmits)
        {
            model.type = MaterialType::Dielectric;
            model.ior = ior;
        }
        else if (material.metallicTexture.empty() && metallic >= One<Float>())
        {
            model.type = MaterialType::Metal;
            if (!material.diffuseTexture.empty())
            {
                model.channelOverride(MaterialChannel::Specular) = meshImage(material.diffuseTexture, false);
            }
        }
        else
        {
            const auto partlyMetal = metallic > Zero<Float>() || !material.metallicTexture.empty();
            const auto coated = largestChannel(material.specular) > Zero<Float>() || material.shininess
                || material.roughness || partlyMetal;
            model.type = coated ? MaterialType::Plastic : MaterialType::Matte;
            const auto amplitude = (ior - One<Float>()) / (ior + One<Float>());
            model.specular = amplitude * amplitude;
            if (!material.metallicTexture.empty())
            {
                model.channelOverride(MaterialChannel::Metalness) =
                    meshImage(material.metallicTexture, true, material.metallicChannel);
            }
            else
            {
                model.metalness = metallic;
            }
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
