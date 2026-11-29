#include "scenemodel/MaterialModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        ChannelModel grey(const Float value)
        {
            return ChannelModel::constant(Color::grey(value));
        }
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
        const auto colored = ChannelModel::constant(color);
        switch (channel)
        {
        case MaterialChannel::Diffusion:
            return type == MaterialType::Matte || type == MaterialType::Plastic ? colored : grey(Zero<Float>());

        case MaterialChannel::Reflectance:
            return type == MaterialType::Matte || type == MaterialType::Emissive ? grey(Zero<Float>()) : grey(One<Float>());

        case MaterialChannel::Specular:
            switch (type)
            {
            case MaterialType::Plastic: return grey(specular);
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
        }
        return grey(Zero<Float>());
    }

    std::optional<ChannelModel>& MaterialModel::channelOverride(const MaterialChannel channel)
    {
        return channels[static_cast<ASizeT>(channel)];
    }

    const std::optional<ChannelModel>& MaterialModel::channelOverride(const MaterialChannel channel) const
    {
        return channels[static_cast<ASizeT>(channel)];
    }
}
