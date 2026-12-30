#include "raytracing/shading/shaders/LayeredShader.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <ranges>

namespace raytracer
{
    LayeredShader::LayeredShader(
        std::unique_ptr<const ObjectShader::MaterialShader> groundIn, std::vector<Layer> layersIn
    ) noexcept
        : ground(std::move(groundIn)), layers(std::move(layersIn))
    {
    }

    LayeredShader::~LayeredShader() = default;

    Float4 LayeredShader::sample(
        const ObjectShader& object, const FacetIntersection& intersection
    ) const noexcept
    {
        // from the top down, so that what is covered needs neither its place nor its channel
        auto sum = Zero<Float4>();
        auto left = One<Float>();
        for (const auto& layer : layers | std::views::reverse)
        {
            const auto share = layer.place.shareAt(intersection);
            // branches: a sample may be an image's lookup
            if (share > Zero<Float>())
            {
                sum += layer.channel->sample(object, intersection) * Float4(left * share);
                left *= One<Float>() - share;
                if (!(left > Zero<Float>()))
                {
                    return sum;
                }
            }
        }
        return sum + ground->sample(object, intersection) * Float4(left);
    }

    bool LayeredShader::samplesImage() const noexcept
    {
        return ground->samplesImage()
            || std::ranges::any_of(layers, [](const auto& layer) { return layer.channel->samplesImage(); });
    }

    bool LayeredShader::takesWidth() const noexcept
    {
        return ground->takesWidth() || std::ranges::any_of(layers, [](const auto& layer)
        {
            return layer.place.hasPatches() || layer.channel->takesWidth();
        });
    }
}
