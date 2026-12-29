#include "read_material.h"

#include "raytracing/geometry/forms/meshes/gltf/GltfImageName.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

namespace raytracer
{
    using namespace vectorization;

    namespace
    {
        using Object = GltfFile::Object;

        // An image that a material names, and how it lies on the surface
        struct TextureUse
        {
            std::string image;
            GltfTexturePlacement placement;
        };

        // A number of an object from the least to the most, the default where it isn't there
        [[nodiscard]] double numberOf(
            const Object* const of, const std::string_view key, const double otherwise, const double least,
            const double most
        ) noexcept
        {
            const auto value = of ? GltfFile::number(*of, key) : std::nullopt;
            return std::clamp(value.value_or(otherwise), least, most);
        }

        // The numbers of an array of an object, those it doesn't have as they are
        template <std::size_t Count>
        void takeNumbers(const Object* const of, const std::string_view key, std::array<double, Count>& numbers)
        {
            const auto* const values = of ? GltfFile::array(*of, key) : nullptr;
            for (std::size_t index = 0; values && index < std::min(Count, values->size()); ++index)
            {
                if (const auto& value = (*values)[index]; value.is_number())
                {
                    numbers[index] = value.is_double() ? value.get_double() : value.to_number<double>();
                }
            }
        }

        constexpr auto MostFactor = 1e6;

        [[nodiscard]] Float3 colourOf(const std::array<double, 3>& rgb, const double scale = 1.0) noexcept
        {
            const auto channel = [scale](const double value)
            {
                return static_cast<Float>(std::clamp(value * scale, 0.0, MostFactor));
            };
            return Float3(channel(rgb[0]), channel(rgb[1]), channel(rgb[2]));
        }

        // Which image a textureInfo of an object names and where it lies
        [[nodiscard]] std::optional<TextureUse> textureOf(
            const GltfFile& gltf, const Object* const of, const std::string_view key, const std::string& name,
            const std::string& material, std::set<std::string>& warnings
        )
        {
            const auto* const info = of ? GltfFile::object(*of, key) : nullptr;
            const auto texture = info ? GltfFile::count(*info, "index") : std::nullopt;
            if (!texture)
            {
                return std::nullopt;
            }
            const auto* const described = gltf.element("textures", *texture);
            const auto source = described ? GltfFile::count(*described, "source") : std::nullopt;
            if (!source)
            {
                // e.g. EXT_texture_webp or KHR_texture_basisu alone
                warnings.insert(
                    "its material " + material + " without its image '" + std::string{key}
                    + "', which is no PNG or JPEG"
                );
                return std::nullopt;
            }
            // the meshes' images repeat, as a glTF texture does without a sampler
            constexpr ASizeT Repeat = 10497;
            const auto samplerIndex = GltfFile::count(*described, "sampler");
            const auto* const sampler = samplerIndex ? gltf.element("samplers", *samplerIndex) : nullptr;
            if (sampler
                && (GltfFile::count(*sampler, "wrapS").value_or(Repeat) != Repeat
                    || GltfFile::count(*sampler, "wrapT").value_or(Repeat) != Repeat))
            {
                warnings.insert(
                    "its material " + material + " with its image '" + std::string{key}
                    + "' repeated, not clamped or mirrored"
                );
            }
            TextureUse use{GltfImageName{name, *source}.text(), {}};
            use.placement.set = GltfFile::count(*info, "texCoord").value_or(Zero<ASizeT>());
            if (const auto* const transform = GltfFile::extension(*info, "KHR_texture_transform"))
            {
                use.placement.set = GltfFile::count(*transform, "texCoord").value_or(use.placement.set);
                std::array scale{1.0, 1.0};
                std::array offset{0.0, 0.0};
                takeNumbers(transform, "scale", scale);
                takeNumbers(transform, "offset", offset);
                use.placement.scaleU = scale[0];
                use.placement.scaleV = scale[1];
                use.placement.offsetU = offset[0];
                use.placement.offsetV = offset[1];
                use.placement.rotation = GltfFile::number(*transform, "rotation").value_or(0.0);
            }
            return use;
        }
    }

    MeshMaterial readMaterial(
        const GltfFile& gltf, const ASizeT index, const std::string& name, GltfTexturePlacement& placement,
        std::set<std::string>& warnings
    )
    {
        MeshMaterial material;
        material.gltf = true;
        const auto* const described = gltf.element("materials", index);
        const auto given = described ? GltfFile::string(*described, "name") : std::nullopt;
        material.name = given && !given->empty() ? std::string{*given} : "material " + std::to_string(index);
        const auto* const surface = described ? GltfFile::object(*described, "pbrMetallicRoughness") : nullptr;
        const auto use = [&](const Object* const of, const std::string_view key)
        {
            return textureOf(gltf, of, key, name, material.name, warnings);
        };

        std::array base{1.0, 1.0, 1.0, 1.0};
        takeNumbers(surface, "baseColorFactor", base);
        const auto alpha = std::clamp(base[3], 0.0, 1.0);
        material.diffuse = colourOf({base[0], base[1], base[2]});
        const auto baseImage = use(surface, "baseColorTexture");
        material.diffuseTexture = baseImage ? baseImage->image : std::string{};

        const auto metallic = numberOf(surface, "metallicFactor", 1.0, 0.0, 1.0);
        const auto roughness = numberOf(surface, "roughnessFactor", 1.0, 0.0, 1.0);
        material.metallic = static_cast<Float>(metallic);
        material.roughness = static_cast<Float>(roughness);
        // an image times 0 needn't be read
        const auto packedImage =
            metallic > 0.0 || roughness > 0.0 ? use(surface, "metallicRoughnessTexture") : std::nullopt;
        if (packedImage && roughness > 0.0)
        {
            material.roughnessTexture = packedImage->image;
            material.roughnessChannel = ImageChannel::Green;
        }
        if (packedImage && metallic > 0.0)
        {
            material.metallicTexture = packedImage->image;
            material.metallicChannel = ImageChannel::Blue;
        }

        const auto normalImage = use(described, "normalTexture");
        if (normalImage)
        {
            const auto* const info = GltfFile::object(*described, "normalTexture");
            material.normalTexture = normalImage->image;
            material.normalStrength = static_cast<Float>(numberOf(info, "scale", 1.0, -MostFactor, MostFactor));
        }

        std::array emission{0.0, 0.0, 0.0};
        takeNumbers(described, "emissiveFactor", emission);
        const auto* const emissive =
            described ? GltfFile::extension(*described, "KHR_materials_emissive_strength") : nullptr;
        material.emission = colourOf(emission, numberOf(emissive, "emissiveStrength", 1.0, 0.0, MostFactor));
        const auto emits = *std::ranges::max_element(emission) > 0.0;
        const auto emissionImage = emits ? use(described, "emissiveTexture") : std::nullopt;
        material.emissionTexture = emissionImage ? emissionImage->image : std::string{};

        const auto* const indices = described ? GltfFile::extension(*described, "KHR_materials_ior") : nullptr;
        material.ior = static_cast<Float>(numberOf(indices, "ior", 1.5, 1.0, MostFactor));

        // the base colour's alpha: cut out below the cutoff, by its image times the factor
        const auto mode = described ? GltfFile::string(*described, "alphaMode").value_or("OPAQUE") : "OPAQUE";
        const auto blended = mode == "BLEND";
        if (mode == "MASK" || (blended && baseImage))
        {
            const auto cutoff = blended ? 0.5 : numberOf(described, "alphaCutoff", 0.5, 0.0, MostFactor);
            // a blended surface's own factor makes it glass (below), its image cuts it out
            const auto factor = blended ? 1.0 : alpha;
            if (baseImage && factor > 0.0)
            {
                material.opacityTexture = baseImage->image;
                material.opacityChannel = ImageChannel::Alpha;
                material.opacityThreshold = static_cast<Float>(cutoff / factor);
            }
            else if (alpha < cutoff)
            {
                material.opacity = Zero<Float>();
                material.invisible = true;
            }
        }
        const auto* const transmitting =
            described ? GltfFile::extension(*described, "KHR_materials_transmission") : nullptr;
        const auto transmitted = numberOf(transmitting, "transmissionFactor", 0.0, 0.0, 1.0);
        if (transmitted >= 0.5)
        {
            material.opacity = static_cast<Float>(1.0 - transmitted);
            warnings.insert("its material " + material.name + " as clear glass, all of it");
        }
        else if (transmitted > 0.0)
        {
            warnings.insert("its material " + material.name + " opaque: it lets less than half of the light through");
        }
        else if (blended && alpha < 1.0)
        {
            material.opacity = static_cast<Float>(alpha);
            warnings.insert("its material " + material.name + " as clear glass in place of blending");
        }
        else if (blended && baseImage)
        {
            warnings.insert("its material " + material.name + " cut out at half its opacity in place of blending");
        }

        // one set of texture coordinates for all of its images
        auto placed = false;
        for (const auto* const image : {&baseImage, &normalImage, &packedImage, &emissionImage})
        {
            if (!*image)
            {
                continue;
            }
            if (!placed)
            {
                placement = (*image)->placement;
                placed = true;
            }
            else if (!((*image)->placement == placement))
            {
                warnings.insert(
                    "its material " + material.name + " with all images at its first one's texture coordinates"
                );
            }
        }
        return material;
    }
}
