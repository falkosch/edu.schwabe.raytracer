#pragma once

#include "../ObjectShader.h"
#include "LayerPlace.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A channel in layers, each a channel of its own with the place where it covers those below it: rock with grass
    // where it is flat and snow above a height. Between them the values mix by the share that a layer covers.
    class LayeredShader final : public Shader<ObjectShader, FacetIntersection, Float4>
    {
    public:
        struct Layer
        {
            std::unique_ptr<const ObjectShader::MaterialShader> channel;
            LayerPlace place;
        };

        // ground: the channel below all layers; layers: from the bottom up
        LayeredShader(std::unique_ptr<const ObjectShader::MaterialShader> ground, std::vector<Layer> layers) noexcept;

        ~LayeredShader() override;

        [[nodiscard]] Float4
        sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        // Whether any of its channels does
        [[nodiscard]] bool samplesImage() const noexcept override;

        // Whether it has patches, or a channel that takes it
        [[nodiscard]] bool takesWidth() const noexcept override;

    private:
        std::unique_ptr<const ObjectShader::MaterialShader> ground;
        std::vector<Layer> layers;
    };
}
