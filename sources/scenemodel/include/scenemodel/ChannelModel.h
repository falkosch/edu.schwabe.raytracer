#pragma once

#include "ChannelKind.h"
#include "Color.h"
#include "NoiseKind.h"

#include <raytracing/common/ImageChannel.h>
#include <raytracing/common/TextureWrap.h>

#include <string>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // The values of one material channel over an object's surface: the fields of its kind apply
    struct ChannelModel
    {
        ChannelKind kind{ChannelKind::Constant};

        // Noise: the generator, its seed and octaves (1 to 8)
        NoiseKind noise{NoiseKind::Perlin};
        int seed{42};
        int octaves{4};

        // Texture: the image in data/textures (Resources::getTexture: a .ppm without the extension, decoded from sRGB
        // unless linear; a scene-linear .pfm, .hdr or .exr with it), and its wrapping; imageChannel: one of its
        // channels as a grey value (Red, Green or Blue: an image that packs a roughness in green and a metalness in
        // blue) in place of its colour (All)
        std::string texture;
        bool linear{};
        raytracer::ImageChannel imageChannel{raytracer::ImageChannel::All};
        raytracer::TextureWrap wrap{raytracer::TextureWrap::Repeat};

        // Product: the factors
        std::vector<ChannelModel> factors;

        // Constant
        Color color{};

        [[nodiscard]] bool operator==(const ChannelModel&) const = default;

        [[nodiscard]] static ChannelModel constant(const Color& color);

        [[nodiscard]] static ChannelModel image(std::string texture);

        [[nodiscard]] static ChannelModel noiseOf(NoiseKind noise, int octaves);

        [[nodiscard]] static ChannelModel normals();

        [[nodiscard]] static ChannelModel product(std::vector<ChannelModel> factors);
    };
}
