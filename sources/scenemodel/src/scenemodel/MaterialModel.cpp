#include "scenemodel/MaterialModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] ChannelModel grey(const Float value)
        {
            return ChannelModel::constant(Color::grey(value));
        }

        [[nodiscard]] bool sameMembers(const MaterialModel& a, const MaterialModel& b)
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [color, type, specular, roughness, ior, absorption, scattering, channels] = a;
            const auto& [otherColor, otherType, otherSpecular, otherRoughness, otherIor, otherAbsorption,
                         otherScattering, otherChannels] = b;
            return type == otherType && color == otherColor && specular == otherSpecular
                && roughness == otherRoughness && ior == otherIor && allTrue(absorption == otherAbsorption)
                && allTrue(scattering == otherScattering) && channels == otherChannels;
        }
    }

    bool MaterialModel::operator==(const MaterialModel& other) const
    {
        return sameMembers(*this, other);
    }

    ChannelModel MaterialModel::effectiveChannel(const MaterialChannel channel) const
    {
        if (const auto& overridden = channelOverride(channel))
        {
            return *overridden;
        }
        return typeChannel(channel);
    }

    ChannelModel MaterialModel::typeChannel(const MaterialChannel channel) const
    {
        auto colored = ChannelModel::constant(color);
        switch (channel)
        {
        case MaterialChannel::Diffusion:
            return type == MaterialType::Matte || type == MaterialType::Plastic || type == MaterialType::Subsurface
                       ? colored
                       : grey(Zero<Float>());

        case MaterialChannel::Reflectance:
            return type == MaterialType::Matte || type == MaterialType::Emissive ? grey(Zero<Float>()) : grey(One<Float>());

        case MaterialChannel::Specular:
            switch (type)
            {
            case MaterialType::Plastic:
            case MaterialType::Subsurface: return grey(specular);
            case MaterialType::Metal: return colored;
            case MaterialType::Dielectric:
                // the specular lobe takes its Fresnel reflectance from the indices; F0 for where the medium is opaque
                return grey(sqr((ior - One<Float>()) / (ior + One<Float>())));
            default: return grey(Zero<Float>());
            }

        case MaterialChannel::Roughness:
            return type == MaterialType::Matte || type == MaterialType::Emissive ? grey(One<Float>()) : grey(roughness);

        case MaterialChannel::Transmittance:
            return type == MaterialType::Dielectric
                       ? ChannelModel::constant(Color{ColorSpace::LinearSRGB, absorption})
                       : grey(Zero<Float>());

        case MaterialChannel::Emittance:
            return type == MaterialType::Emissive ? colored : grey(Zero<Float>());

        case MaterialChannel::Subsurface:
            return type == MaterialType::Subsurface
                       ? ChannelModel::constant(Color{ColorSpace::LinearSRGB, scattering})
                       : grey(Zero<Float>());
        }
        return grey(Zero<Float>());
    }

    std::optional<ChannelModel>& MaterialModel::channelOverride(const MaterialChannel channel) noexcept
    {
        return channels[static_cast<ASizeT>(channel)];
    }

    const std::optional<ChannelModel>& MaterialModel::channelOverride(const MaterialChannel channel) const noexcept
    {
        return channels[static_cast<ASizeT>(channel)];
    }
}
