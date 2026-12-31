#include "scenemodel/moss.h"
#include "../stdafx.h"

#include <cmath>

namespace scenemodel
{
    namespace
    {
        // Up to which slope moss covers a surface, when it begins to grow and when it has grown over it, and over how
        // many degrees it thins out: it needs the water that stays on what faces up
        constexpr auto FirstSlope = static_cast<Float>(50);
        constexpr auto LastSlope = static_cast<Float>(95);
        constexpr auto SlopeBlend = static_cast<Float>(35);

        // By the trunk's radius: its patches' size, its cushions' and how high they are
        constexpr auto PatchSize = static_cast<Float>(2.5);
        constexpr auto CushionSize = static_cast<Float>(0.35);
        constexpr auto CushionHeight = static_cast<Float>(0.1);
        constexpr auto PatchSoftness = static_cast<Float>(0.35);

        [[nodiscard]] bool isDiffuse(const MaterialType type) noexcept
        {
            return type == MaterialType::Matte || type == MaterialType::Plastic || type == MaterialType::Translucent;
        }

        [[nodiscard]] ChannelModel grey(const Float value)
        {
            return ChannelModel::constant(Color::linearSRGB(value, value, value));
        }
    }

    MaterialModel mossy(const MaterialModel& material, const Float cover, const Float thickness, const int seed)
    {
        const auto share = clamp(cover, Zero<Float>(), One<Float>());
        if (!(share > Zero<Float>()) || !isDiffuse(material.type))
        {
            return material;
        }
        LayerPlaceModel place;
        place.steepest = mix(FirstSlope, LastSlope, share);
        place.slopeBlend = SlopeBlend;
        place.cover = share;
        place.patchSize = PatchSize * thickness;
        place.patchSoftness = PatchSoftness;
        place.seed = seed;
        const auto over = [&place](const ChannelModel& below, ChannelModel moss)
        {
            moss.place = place;
            return ChannelModel::layered({below, std::move(moss)});
        };

        auto overgrown = material;
        overgrown.channelOverride(MaterialChannel::Diffusion) = over(
            material.effectiveChannel(MaterialChannel::Diffusion),
            ChannelModel::constant(Color::linearSRGB(
                static_cast<Float>(0.05), static_cast<Float>(0.085), static_cast<Float>(0.016)
            ))
        );
        // both heights as shares of the material's own
        const auto height = CushionHeight * thickness;
        const auto bumpy = material.bumpy();
        overgrown.bumpHeight = bumpy ? material.bumpHeight : height;
        SolidNoiseModel cushions;
        cushions.size = Float3(CushionSize * thickness);
        cushions.seed = seed;
        overgrown.channelOverride(MaterialChannel::Bump) = over(
            bumpy ? material.effectiveChannel(MaterialChannel::Bump) : grey(Zero<Float>()),
            ChannelModel::product({grey(height / overgrown.bumpHeight), ChannelModel::solidNoiseOf(cushions)})
        );
        return overgrown;
    }
}
