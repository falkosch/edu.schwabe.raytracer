#include "scenemodel/MaterialModel.h"
#include "../stdafx.h"

#include "scenemodel/color_conversion.h"
#include "scenemodel/metal_spectra.h"
#include "scenemodel/substance_properties.h"
#include "scenemodel/two_sided_colors.h"

#include <algorithm>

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
            const auto& [color, type, specular, roughness, ior, absorptionColor, absorptionDistance,
                         scatteringDistance, scatteringTint, translucency, transmitted, sheen, subsurfaceMethod,
                         anisotropy, cloudiness, brightness, metal, glass, abbeNumber, filmThickness, filmIor,
                         metalness, beyondVisible, heat, bumpHeight, channels] = a;
            const auto& [otherColor, otherType, otherSpecular, otherRoughness, otherIor, otherAbsorptionColor,
                         otherAbsorptionDistance, otherScatteringDistance, otherScatteringTint, otherTranslucency,
                         otherTransmitted, otherSheen, otherSubsurfaceMethod, otherAnisotropy, otherCloudiness,
                         otherBrightness, otherMetal, otherGlass, otherAbbeNumber, otherFilmThickness, otherFilmIor,
                         otherMetalness,
                         otherBeyondVisible, otherHeat, otherBumpHeight, otherChannels] = b;
            return type == otherType && color == otherColor && specular == otherSpecular
                && roughness == otherRoughness && ior == otherIor && absorptionColor == otherAbsorptionColor
                && absorptionDistance == otherAbsorptionDistance && scatteringDistance == otherScatteringDistance
                && scatteringTint == otherScatteringTint && translucency == otherTranslucency
                && transmitted == otherTransmitted && sheen == otherSheen
                && subsurfaceMethod == otherSubsurfaceMethod && anisotropy == otherAnisotropy
                && cloudiness == otherCloudiness && brightness == otherBrightness && metal == otherMetal
                && glass == otherGlass && abbeNumber == otherAbbeNumber && filmThickness == otherFilmThickness
                && filmIor == otherFilmIor && metalness == otherMetalness
                && beyondVisible == otherBeyondVisible && heat == otherHeat && bumpHeight == otherBumpHeight
                && channels == otherChannels;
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
            if (type == MaterialType::Dielectric && cloudiness > Zero<Float>())
            {
                // milk glass: the share of what the surface lets pass that the color diffuses (a measured spectrum
                // kept as one, times the cloudiness)
                if (color.space == ColorSpace::Spectrum)
                {
                    return ChannelModel::product({colored, grey(cloudiness)});
                }
                return ChannelModel::constant(Color{ColorSpace::LinearSRGB, toLinearSRGB(color) * Float3(cloudiness)});
            }
            if (twoSided())
            {
                // all that it sends on, to either side
                return ChannelModel::constant(twoSidedColors(color, *transmitted).diffusion);
            }
            return type == MaterialType::Matte || type == MaterialType::Plastic || type == MaterialType::Subsurface
                       || type == MaterialType::Translucent
                       ? colored
                       : grey(Zero<Float>());

        case MaterialChannel::Reflectance:
            return type == MaterialType::Matte || type == MaterialType::Emissive
                       || (type == MaterialType::Translucent && !glossy())
                       ? grey(Zero<Float>())
                       : grey(One<Float>());

        case MaterialChannel::Specular:
            switch (type)
            {
            case MaterialType::Plastic:
            case MaterialType::Subsurface: return grey(specular);
            case MaterialType::Translucent: return grey(max(sheen, Zero<Float>()));
            case MaterialType::Metal:
                return metal ? ChannelModel::constant(Color::ofSpectrum(metalReflectance(*metal))) : colored;
            case MaterialType::Dielectric:
                // the specular lobe takes its Fresnel reflectance from the indices; F0 for where the medium is opaque
                return grey(sqr((effectiveIor() - One<Float>()) / (effectiveIor() + One<Float>())));
            default: return grey(Zero<Float>());
            }

        case MaterialChannel::Roughness:
            return type == MaterialType::Matte || type == MaterialType::Emissive
                       || (type == MaterialType::Translucent && !glossy())
                       ? grey(One<Float>())
                       : grey(roughness);

        case MaterialChannel::Transmittance:
            return type == MaterialType::Dielectric
                       ? ChannelModel::constant(Color{ColorSpace::LinearSRGB, absorptionLengths()})
                       : grey(Zero<Float>());

        case MaterialChannel::Emittance:
            return type == MaterialType::Emissive ? colored : grey(Zero<Float>());

        case MaterialChannel::Subsurface:
            return scatters()
                       ? ChannelModel::constant(Color{ColorSpace::LinearSRGB, scatteringLengths()})
                       : grey(Zero<Float>());

        case MaterialChannel::Translucency:
            if (twoSided())
            {
                return ChannelModel::constant(twoSidedColors(color, *transmitted).translucency);
            }
            return type == MaterialType::Translucent ? grey(translucency) : grey(Zero<Float>());

        case MaterialChannel::Film: return filmed() ? grey(One<Float>()) : grey(Zero<Float>());

        case MaterialChannel::Metalness:
            return type == MaterialType::Plastic ? grey(metalness) : grey(Zero<Float>());

        case MaterialChannel::Bump: return ChannelModel::solidNoiseOf({});
        }
        return grey(Zero<Float>());
    }

    bool MaterialModel::twoSided() const noexcept
    {
        return type == MaterialType::Translucent && transmitted.has_value();
    }

    bool MaterialModel::glossy() const noexcept
    {
        return type == MaterialType::Translucent && sheen > Zero<Float>();
    }

    std::optional<raytracer::spectral::Metal> MaterialModel::measuredMetal() const
    {
        if (type != MaterialType::Metal || channelOverride(MaterialChannel::Specular))
        {
            return std::nullopt;
        }
        return metal;
    }

    Float MaterialModel::effectiveIor() const noexcept
    {
        return type == MaterialType::Dielectric && glass ? raytracer::spectral::Dispersion::indexOf(*glass) : ior;
    }

    raytracer::spectral::Dispersion MaterialModel::dispersion() const noexcept
    {
        if (type != MaterialType::Dielectric)
        {
            return {};
        }
        if (glass)
        {
            return raytracer::spectral::Dispersion::of(*glass);
        }
        const auto cauchy = raytracer::spectral::Dispersion::abbe(abbeNumber);
        return cauchy.keepsIndicesPositive(ior) ? cauchy : raytracer::spectral::Dispersion();
    }

    bool MaterialModel::bumpy() const noexcept
    {
        const auto& heights = channelOverride(MaterialChannel::Bump);
        return wavy() || (bumpHeight != Zero<Float>() && !(heights && heights->kind == ChannelKind::Constant));
    }

    bool MaterialModel::wavy() const noexcept
    {
        const auto& heights = channelOverride(MaterialChannel::Bump);
        return heights && heights->kind == ChannelKind::Waves;
    }

    bool MaterialModel::hasWaves() const noexcept
    {
        return std::ranges::any_of(channels, [](const auto& channel) { return channel && channel->hasWaves(); });
    }

    bool MaterialModel::filmed() const noexcept
    {
        return type == MaterialType::Dielectric && filmThickness > Zero<Float>();
    }

    bool MaterialModel::partlyMetal() const noexcept
    {
        return type == MaterialType::Plastic
            && (metalness > Zero<Float>() || channelOverride(MaterialChannel::Metalness).has_value());
    }

    Float3 MaterialModel::absorptionLengths() const noexcept
    {
        const auto transmitted = clamp(
            toLinearSRGB(absorptionColor), Float3(MinTransmission), Float3(One<Float>() - MinTransmission)
        );
        return Float3(absorptionDistance) / -log(transmitted);
    }

    Substance MaterialModel::substance() const noexcept
    {
        using raytracer::spectral::Metal;
        if (heat.substance)
        {
            return *heat.substance;
        }
        switch (type)
        {
        case MaterialType::Metal:
            if (metal)
            {
                switch (*metal)
                {
                case Metal::Cu: return Substance::Copper;
                case Metal::Au: return Substance::Gold;
                case Metal::Al: return Substance::Aluminium;
                case Metal::Ag: return Substance::Silver;
                default: break;
                }
            }
            return Substance::Steel;
        case MaterialType::Dielectric:
            return glass == raytracer::spectral::Glass::Water ? Substance::Water : Substance::Glass;
        case MaterialType::Subsurface: return Substance::Skin;
        case MaterialType::Translucent: return Substance::Paper;
        case MaterialType::Matte: return Substance::Plaster;
        default: return Substance::Plastic;
        }
    }

    raytracer::HeatProperties MaterialModel::heatProperties() const noexcept
    {
        constexpr auto MetersPerMillimeter = static_cast<Float>(0.001);
        const auto made = substanceProperties(substance());
        auto properties = raytracer::HeatProperties();
        properties.metalEmissivity = static_cast<Float>(0.05);
        properties.emissivity = made.emissivity;
        properties.metal = type == MaterialType::Metal;
        switch (type)
        {
        case MaterialType::Metal:
        case MaterialType::Dielectric: properties.specular = One<Float>(); break;
        case MaterialType::Plastic:
        case MaterialType::Subsurface: properties.specular = specular; break;
        case MaterialType::Translucent: properties.specular = max(sheen, Zero<Float>()); break;
        default: break;
        }
        // (a substance or an emissivity of its own makes diamond opaque: a coated one)
        if (type == MaterialType::Dielectric && glass == raytracer::spectral::Glass::Diamond && !heat.substance)
        {
            properties.refractionIndex = effectiveIor();
        }
        if (heat.emissivity)
        {
            properties.emissivity = *heat.emissivity;
            properties.refractionIndex.reset();
        }
        if (heat.refractionIndex)
        {
            properties.refractionIndex = heat.refractionIndex;
        }
        properties.conduction.conductivity = made.conductivity;
        properties.conduction.capacity = made.capacity;
        if (const auto thickness = heat.thickness.value_or(made.thickness); thickness > Zero<Float>())
        {
            properties.conduction.thickness = thickness * MetersPerMillimeter;
        }
        return properties;
    }

    std::optional<MaterialChannel> MaterialModel::beyondVisibleChannel() const noexcept
    {
        if (type == MaterialType::Emissive || beyondVisible.empty())
        {
            return std::nullopt;
        }
        switch (type)
        {
        case MaterialType::Metal: return MaterialChannel::Specular;
        case MaterialType::Dielectric:
            return channelOverride(MaterialChannel::Transmittance) ? std::nullopt
                                                                   : std::optional{MaterialChannel::Transmittance};
        default: return MaterialChannel::Diffusion;
        }
    }

    bool MaterialModel::absorbs() const noexcept
    {
        return anyTrue(toLinearSRGB(absorptionColor) < One<Float3>());
    }

    Float3 MaterialModel::scatteringLengths() const noexcept
    {
        return max(Float3(scatteringDistance) * toLinearSRGB(scatteringTint), Zero<Float3>());
    }

    bool MaterialModel::scatters() const noexcept
    {
        return type == MaterialType::Subsurface || (type == MaterialType::Dielectric && cloudiness > Zero<Float>());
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
