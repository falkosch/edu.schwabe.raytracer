#include "scenemodel/ChannelModel.h"
#include "../stdafx.h"

#include <algorithm>

namespace scenemodel
{
    ChannelModel ChannelModel::constant(const Color& color)
    {
        ChannelModel channel;
        channel.color = color;
        return channel;
    }

    ChannelModel ChannelModel::image(std::string texture)
    {
        ChannelModel channel;
        channel.kind = ChannelKind::Texture;
        channel.texture = std::move(texture);
        return channel;
    }

    ChannelModel ChannelModel::noiseOf(const NoiseKind noise, const int octaves)
    {
        ChannelModel channel;
        channel.kind = ChannelKind::Noise;
        channel.noise = noise;
        channel.octaves = octaves;
        return channel;
    }

    ChannelModel ChannelModel::solidNoiseOf(const SolidNoiseModel& noise)
    {
        ChannelModel channel;
        channel.kind = ChannelKind::SolidNoise;
        channel.solidNoise = noise;
        return channel;
    }

    ChannelModel ChannelModel::wavesOf(const WavesModel& waves)
    {
        ChannelModel channel;
        channel.kind = ChannelKind::Waves;
        channel.waves = waves;
        return channel;
    }

    ChannelModel ChannelModel::normals()
    {
        ChannelModel channel;
        channel.kind = ChannelKind::Normals;
        return channel;
    }

    ChannelModel ChannelModel::product(std::vector<ChannelModel> factors)
    {
        ChannelModel channel;
        channel.kind = ChannelKind::Product;
        channel.factors = std::move(factors);
        return channel;
    }

    ChannelModel ChannelModel::layered(std::vector<ChannelModel> layers)
    {
        ChannelModel channel;
        channel.kind = ChannelKind::Layers;
        channel.layers = std::move(layers);
        return channel;
    }

    bool ChannelModel::hasWaves() const noexcept
    {
        const auto wavy = [](const ChannelModel& channel) { return channel.hasWaves(); };
        return kind == ChannelKind::Waves || (kind == ChannelKind::Product && std::ranges::any_of(factors, wavy))
            || (kind == ChannelKind::Layers && std::ranges::any_of(layers, wavy));
    }
}
