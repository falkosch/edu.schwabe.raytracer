#include "scenemodel/ChannelModel.h"
#include "../stdafx.h"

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
}
