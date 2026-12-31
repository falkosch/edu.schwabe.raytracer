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
        // Perlin or Simplex noise over the texture coordinates
        Noise,
        // Noise that fills the object's space, in lengths of the scene
        SolidNoise,
        // The waves that a wind raises on water, as heights for the bump channel
        Waves,
        // The surface normal as a colour
        Normals,
        // The product of other channels
        Product,
        // Channels over each other, each where its place says: rock, grass where it is flat, snow above a height
        Layers,
    };
}
