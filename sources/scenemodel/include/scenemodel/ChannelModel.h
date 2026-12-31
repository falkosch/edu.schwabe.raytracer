#pragma once

#include "ChannelKind.h"
#include "Color.h"
#include "LayerPlaceModel.h"
#include "NoiseKind.h"
#include "SolidNoiseModel.h"
#include "WavesModel.h"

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

        // SolidNoise
        SolidNoiseModel solidNoise{};

        // Waves
        WavesModel waves{};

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

        // Layers: the channels from the bottom up, each with its place, where it covers those below it. The lowest one
        // lies everywhere, whatever its place
        std::vector<ChannelModel> layers;
        // As a layer of another channel: where it lies
        LayerPlaceModel place{};

        // Constant
        Color color{};

        [[nodiscard]] bool operator==(const ChannelModel&) const = default;

        [[nodiscard]] static ChannelModel constant(const Color& color);

        [[nodiscard]] static ChannelModel image(std::string texture);

        [[nodiscard]] static ChannelModel noiseOf(NoiseKind noise, int octaves);

        [[nodiscard]] static ChannelModel solidNoiseOf(const SolidNoiseModel& noise);

        [[nodiscard]] static ChannelModel wavesOf(const WavesModel& waves);

        [[nodiscard]] static ChannelModel normals();

        [[nodiscard]] static ChannelModel product(std::vector<ChannelModel> factors);

        [[nodiscard]] static ChannelModel layered(std::vector<ChannelModel> layers);

        // Whether waves are in it, itself, a factor or a layer: they are as large as the scene's metres say
        [[nodiscard]] bool hasWaves() const noexcept;
    };
}
