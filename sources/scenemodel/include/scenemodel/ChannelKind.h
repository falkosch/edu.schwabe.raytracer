#pragma once

namespace scenemodel
{
    // What a material channel takes its values from (ChannelModel)
    enum class ChannelKind
    {
        // One colour or value everywhere
        Constant,
        // An image of data/textures
        Texture,
        // Perlin or Simplex noise
        Noise,
        // The surface normal as a colour
        Normals,
        // The product of other channels
        Product,
    };
}
