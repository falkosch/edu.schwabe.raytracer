#include "raytracing/shading/ObjectShader.h"
#include "../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/common/RefractionIndices.h"
#include "raytracing/shading/beer_lambert_transmittance.h"
#include "raytracing/shading/brdf/SpecularFresnel.h"
#include "raytracing/shading/color/rgb_luminance.h"
#include "raytracing/shading/heat/HeatReflection.h"
#include "raytracing/shading/heat/heat_roughness.h"
#include "raytracing/shading/shaders/ConstShader.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // Whether a transmittance channel may give absorption lengths above 0 somewhere: anything but a constant
        // without any (none set: nothing passes)
        [[nodiscard]] bool mayTransmitBy(const ObjectShader::MaterialShader* const transmittance) noexcept
        {
            if (!transmittance)
            {
                return false;
            }
            const auto* const constant =
                dynamic_cast<const ConstShader<ObjectShader, FacetIntersection, Float4>*>(transmittance);
            return !constant || anyTrue3(constant->getConstant() > Zero<Float4>());
        }

        // A channel's RGB where its shader is a constant (nullptr elsewhere)
        [[nodiscard]] const Float4* constantOf(const ObjectShader::MaterialShader* const shader) noexcept
        {
            const auto* const constant =
                dynamic_cast<const ConstShader<ObjectShader, FacetIntersection, Float4>*>(shader);
            return constant ? &constant->getConstant() : nullptr;
        }

        // A constant channel's colour prepared as a reflectance or without a bound
        [[nodiscard]] std::optional<Float4>
        preparedColour(const ObjectShader::MaterialShader* const shader, const bool unbounded) noexcept
        {
            const auto* const constant = constantOf(shader);
            if (!constant)
            {
                return std::nullopt;
            }
            return unbounded ? spectral::unboundedColour(*constant) : spectral::reflectanceColour(*constant);
        }

        // The most of a constant channel's RGB, at most 1; 1 for one that varies
        [[nodiscard]] Float mostOf(const ObjectShader::MaterialShader* const shader) noexcept
        {
            const auto* const constant = constantOf(shader);
            return constant ? clamp(max3(*constant), Zero<Float>(), One<Float>()) : One<Float>();
        }

        // ObjectShader::PreparedChannels::causticStrength of a material
        [[nodiscard]] Float causticStrengthOf(const ObjectShader::Material& material) noexcept
        {
            if (mayTransmitBy(material.transmittance.get()))
            {
                return One<Float>();
            }
            const auto* const roughness = constantOf(material.roughness.get());
            if (!roughness || x(*roughness) > brdf::MirrorRoughness)
            {
                return Zero<Float>();
            }
            const auto metal = material.metalness ? mostOf(material.metalness.get()) : Zero<Float>();
            return mostOf(material.reflectance.get()) * max(mostOf(material.specular.get()), metal);
        }

        // What can be prepared of a material's channels (ObjectShader::PreparedChannels): the tables are computed
        // on their first use here, as the scene is built
        void prepareChannels(ObjectShader::Material& material) noexcept
        {
            auto& prepared = material.prepared;
            prepared.diffusion = preparedColour(material.diffusion.get(), false);
            prepared.reflectance = preparedColour(material.reflectance.get(), false);
            prepared.specular = preparedColour(material.specular.get(), false);
            prepared.translucency = preparedColour(material.translucency.get(), false);
            prepared.emittance = preparedColour(material.emittance.get(), true);
            prepared.subsurface = preparedColour(material.subsurface.get(), true);
            const auto* const transmittance = constantOf(material.transmittance.get());
            prepared.transmittance = transmittance
                                         ? std::optional{SpectralContext::absorptionColourOf(*transmittance)}
                                         : std::nullopt;
            const auto channels = std::array{
                material.diffusion.get(), material.reflectance.get(), material.specular.get(),
                material.roughness.get(), material.transmittance.get(), material.refractionEta.get(),
                material.emittance.get(), material.subsurface.get(), material.translucency.get(),
                material.filmThickness.get(), material.metalness.get(),
                static_cast<const ObjectShader::MaterialShader*>(material.normal.get())
            };
            prepared.samplesImages = std::ranges::any_of(
                channels, [](const auto* const shader) { return shader && shader->samplesImage(); }
            );
            prepared.takesWidth = std::ranges::any_of(
                channels, [](const auto* const shader) { return shader && shader->takesWidth(); }
            );
            prepared.causticStrength = causticStrengthOf(material);
        }
    }

    ObjectShader::ObjectShader() noexcept
    {
        resetTextureMatrix();
    }

    ObjectShader::~ObjectShader() = default;

    const ObjectShader::MaterialShader* ObjectShader::getDiffusionShader() const noexcept
    {
        return material.diffusion.get();
    }

    void ObjectShader::setDiffusionShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.diffusion = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getReflectanceShader() const noexcept
    {
        return material.reflectance.get();
    }

    void ObjectShader::setReflectanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.reflectance = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getSpecularShader() const noexcept
    {
        return material.specular.get();
    }

    void ObjectShader::setSpecularShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.specular = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getRoughnessShader() const noexcept
    {
        return material.roughness.get();
    }

    void ObjectShader::setRoughnessShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.roughness = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getTransmittanceShader() const noexcept
    {
        return material.transmittance.get();
    }

    void ObjectShader::setTransmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.transmittance = std::move(value);
        prepareChannels(material);
        updateTransmits();
    }

    const ObjectShader::MaterialShader* ObjectShader::getRefractionEtaShader() const noexcept
    {
        return material.refractionEta.get();
    }

    void ObjectShader::setRefractionEtaShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.refractionEta = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getEmittanceShader() const noexcept
    {
        return material.emittance.get();
    }

    const ObjectShader::ChannelSpectrum& ObjectShader::getEmittanceSpectrum() const noexcept
    {
        return material.emittanceSpectrum;
    }

    void ObjectShader::setEmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.emittance = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getSubsurfaceShader() const noexcept
    {
        return material.subsurface.get();
    }

    void ObjectShader::setSubsurfaceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.subsurface = std::move(value);
        prepareChannels(material);
    }

    SubsurfaceMethod ObjectShader::getSubsurfaceMethod() const noexcept
    {
        return material.subsurfaceMethod;
    }

    void ObjectShader::setSubsurfaceMethod(const SubsurfaceMethod value) noexcept
    {
        material.subsurfaceMethod = value;
    }

    Float ObjectShader::getSubsurfaceAnisotropy() const noexcept
    {
        return material.subsurfaceAnisotropy;
    }

    void ObjectShader::setSubsurfaceAnisotropy(const Float value) noexcept
    {
        material.subsurfaceAnisotropy = value;
    }

    const spectral::Dispersion& ObjectShader::getDispersion() const noexcept
    {
        return material.dispersion;
    }

    void ObjectShader::setDispersion(const spectral::Dispersion& value) noexcept
    {
        material.dispersion = value;
    }

    const ObjectShader::MaterialShader* ObjectShader::getFilmThicknessShader() const noexcept
    {
        return material.filmThickness.get();
    }

    void ObjectShader::setFilm(std::unique_ptr<const MaterialShader> thickness, const Float index) noexcept
    {
        material.filmThickness = std::move(thickness);
        material.filmIndex = index;
        prepareChannels(material);
    }

    Float ObjectShader::getFilmIndex() const noexcept
    {
        return material.filmIndex;
    }

    const ObjectShader::MaterialShader* ObjectShader::getMetalnessShader() const noexcept
    {
        return material.metalness.get();
    }

    void ObjectShader::setMetalnessShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.metalness = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::MaterialShader* ObjectShader::getTranslucencyShader() const noexcept
    {
        return material.translucency.get();
    }

    void ObjectShader::setTranslucencyShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.translucency = std::move(value);
        prepareChannels(material);
    }

    const ObjectShader::ScatteringGroup* ObjectShader::getScatteringGroup(const ASizeT index) const noexcept
    {
        // as materialAt
        if (index == 0 || index > operandMaterials.size())
        {
            return scatteringGroup.get();
        }
        return index <= operandScatteringGroups.size() ? operandScatteringGroups[index - 1].get() : nullptr;
    }

    void ObjectShader::setScatteringGroup(std::shared_ptr<const ScatteringGroup> value, const ASizeT index)
    {
        if (index == 0)
        {
            scatteringGroup = std::move(value);
            return;
        }
        if (index > operandScatteringGroups.size())
        {
            if (!value)
            {
                return;
            }
            operandScatteringGroups.resize(index);
        }
        operandScatteringGroups[index - 1] = std::move(value);
    }

    UInt_32 ObjectShader::getGroupMaterial(const ScatteringGroup& group) const noexcept
    {
        for (auto operand = Zero<ASizeT>(); operand < operandScatteringGroups.size(); ++operand)
        {
            if (operandScatteringGroups[operand].get() == &group)
            {
                return static_cast<UInt_32>(operand + One<ASizeT>());
            }
        }
        return Zero<UInt_32>();
    }

    void ObjectShader::setMaterial(Material value) noexcept
    {
        material = std::move(value);
        prepareChannels(material);
        updateTransmits();
    }

    const std::vector<ObjectShader::Material>& ObjectShader::getOperandMaterials() const noexcept
    {
        return operandMaterials;
    }

    void ObjectShader::setOperandMaterials(std::vector<Material> value) noexcept
    {
        operandMaterials = std::move(value);
        for (auto& operand : operandMaterials)
        {
            prepareChannels(operand);
        }
        updateTransmits();
        if (operandScatteringGroups.size() > operandMaterials.size())
        {
            operandScatteringGroups.resize(operandMaterials.size());
        }
    }

    const ObjectShader::Material& ObjectShader::materialAt(const FacetIntersection& intersection) const noexcept
    {
        if (intersection.material == 0 || intersection.material > operandMaterials.size())
        {
            return material;
        }
        return operandMaterials[intersection.material - 1];
    }

    Float ObjectShader::metalnessAt(const Material& at, const FacetIntersection& intersection) const noexcept
    {
        if (!at.metalness)
        {
            return Zero<Float>();
        }
        const auto metalness = x(at.metalness->sample(*this, intersection));
        return metalness > Zero<Float>() ? min(metalness, One<Float>()) : Zero<Float>();
    }

    bool ObjectShader::isLightEmitter() const noexcept
    {
        return emittedLight != nullptr;
    }

    const LightInfo* ObjectShader::getEmittedLight() const noexcept
    {
        return emittedLight;
    }

    void ObjectShader::setLightEmitter(const LightInfo* const light) noexcept
    {
        emittedLight = light;
    }

    void ObjectShader::resetTextureMatrix() noexcept
    {
        textureTransformInfo = TextureTransformInfo();
        updateTextureMatrix();
    }

    void ObjectShader::rotateTexture(const Float angle) noexcept
    {
        textureTransformInfo.rotation += angle;
        updateTextureMatrix();
    }

    void ObjectShader::translateTexture(const Float2& translationIn) noexcept
    {
        textureTransformInfo.translation += translationIn;
        updateTextureMatrix();
    }

    void ObjectShader::scaleTexture(const Float2& scaleIn) noexcept
    {
        textureTransformInfo.scale *= scaleIn;
        updateTextureMatrix();
    }

    void ObjectShader::updateTextureMatrix() noexcept
    {
        // transforms are applied in reverse order, like in OGL!
        textureMatrix = vectorization::scale(
            vectorization::rotate(
                vectorization::translate(Identity<MFloat4x4>(), convert<Float4>(textureTransformInfo.translation)),
                textureTransformInfo.rotation, OneZ<Float4>()
            ),
            xy_xy(convert<Float4>(textureTransformInfo.scale), One<Float4>())
        );
    }

    SurfaceShading ObjectShader::sample(const SceneShader&, const SceneIntersection& intersection) const noexcept
    {
        return shade(intersection, SpectralContext(spectral::LAMBDA_MIN + spectral::LAMBDA_RANGE * Half<Float>()));
    }

    bool ObjectShader::mayTransmit() const noexcept
    {
        return transmits;
    }

    bool ObjectShader::castsCaustics(const FacetIntersection& intersection) const noexcept
    {
        return materialAt(intersection).prepared.causticStrength > Zero<Float>();
    }

    Float ObjectShader::causticStrength() const noexcept
    {
        auto strength = material.prepared.causticStrength;
        for (const auto& operand : operandMaterials)
        {
            strength = max(strength, operand.prepared.causticStrength);
        }
        return strength;
    }

    void ObjectShader::updateTransmits() noexcept
    {
        transmits = mayTransmitBy(material.transmittance.get());
        for (const auto& operand : operandMaterials)
        {
            transmits = transmits || mayTransmitBy(operand.transmittance.get());
        }
    }

    Float4 ObjectShader::sampleTransmittance(const FacetIntersection& intersection) const noexcept
    {
        return materialAt(intersection).transmittance->sample(*this, intersection);
    }

    Float4 ObjectShader::sampleRefractionEta(const FacetIntersection& intersection) const noexcept
    {
        return materialAt(intersection).refractionEta->sample(*this, intersection);
    }

    bool ObjectShader::emitsAt(const FacetIntersection& intersection) const noexcept
    {
        return anyTrue3(materialAt(intersection).emittance->sample(*this, intersection) > Zero<Float4>());
    }

    bool ObjectShader::samplesImagesAt(const FacetIntersection& intersection) const noexcept
    {
        return materialAt(intersection).prepared.samplesImages
            || (temperature.pattern && temperature.pattern->samplesImage());
    }

    bool ObjectShader::samplesImages() const noexcept
    {
        return material.prepared.samplesImages || (temperature.pattern && temperature.pattern->samplesImage())
            || std::ranges::any_of(operandMaterials, [](const auto& named) { return named.prepared.samplesImages; });
    }

    bool ObjectShader::takesWidthAt(const FacetIntersection& intersection) const noexcept
    {
        return materialAt(intersection).prepared.takesWidth
            || (temperature.pattern && temperature.pattern->takesWidth());
    }

    bool ObjectShader::takesWidth() const noexcept
    {
        return material.prepared.takesWidth || (temperature.pattern && temperature.pattern->takesWidth())
            || std::ranges::any_of(operandMaterials, [](const auto& named) { return named.prepared.takesWidth; });
    }

    void ObjectShader::bendNormal(SceneIntersection& hit, const Float4& direction) const noexcept
    {
        // a branch: few materials have one
        if (const auto* const normal = materialAt(hit).normal.get())
        {
            hit.bend(normal->sample(*this, hit), direction);
        }
    }

    Float4 ObjectShader::sampleDiffusion(const FacetIntersection& intersection) const noexcept
    {
        const auto& at = materialAt(intersection);
        // a spectrum's colour multiplies a product's RGB (1 elsewhere: the same value)
        const auto diffusion = at.diffusion->sample(*this, intersection) * at.diffusionSpectrum.rgb;
        // a branch: few materials have a metalness
        return at.metalness ? diffusion * Float4(One<Float>() - metalnessAt(at, intersection)) : diffusion;
    }

    spectral::Spectrum ObjectShader::reflectanceAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        return channelReflectance(
            *at.reflectance, at.reflectanceSpectrum, at.prepared.reflectance, intersection, spectralContext
        );
    }

    spectral::Spectrum ObjectShader::diffusionAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        const auto diffusion = channelReflectance(
            *at.diffusion, at.diffusionSpectrum, at.prepared.diffusion, intersection, spectralContext
        );
        return at.metalness ? diffusion * (One<Float>() - metalnessAt(at, intersection)) : diffusion;
    }

    spectral::Spectrum ObjectShader::absorptionLengthsAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        return channelAbsorption(
            *at.transmittance, at.transmittanceSpectrum, at.prepared.transmittance, intersection, spectralContext
        );
    }

    std::optional<brdf::ThinFilm> ObjectShader::filmAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        // a branch: most materials have no film
        if (!at.filmThickness)
        {
            return std::nullopt;
        }
        const auto thickness = x(at.filmThickness->sample(*this, intersection));
        // (one that is no number isn't either)
        if (!(thickness > Zero<Float>()))
        {
            return std::nullopt;
        }
        return brdf::ThinFilm::of(at.filmIndex, thickness, spectralContext.wavelengths);
    }

    // The channel's spectrum with its colour beyond the visible, where the context sees that (a branch: the observer
    // doesn't, and few materials have one)
    static spectral::Spectrum withInvisible(
        const spectral::Spectrum& visible, const ObjectShader::ChannelSpectrum& spectrum,
        const SpectralContext& spectralContext
    ) noexcept
    {
        if (spectrum.beyond == ObjectShader::ChannelSpectrum::None || spectralContext.range.isVisible())
        {
            return visible;
        }
        const auto share = (spectrum.nearInfrared ? spectralContext.nearInfraredShare : Zero<Float8>())
            + (spectrum.ultraviolet ? spectralContext.ultravioletShare : Zero<Float8>());
        return spectral::Spectrum{
            visible.data * (One<Float8>() - share) + spectralContext.colorSpectrum(spectrum.beyond).data * share
        };
    }

    spectral::Spectrum ObjectShader::channelReflectance(
        const MaterialShader& shader, const ChannelSpectrum& spectrum, const std::optional<Float4>& prepared,
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        // a branch: most channels have no spectrum, and a measured one alone samples no shader
        if (spectrum.alone)
        {
            return withInvisible(spectralContext.colorSpectrum(spectrum.index), spectrum, spectralContext);
        }
        const auto rgb = prepared ? spectralContext.fromColour(*prepared)
                                  : spectralContext.reflectanceFromRGB(shader.sample(*this, intersection));
        return withInvisible(
            spectrum.index == ChannelSpectrum::None ? rgb : rgb * spectralContext.colorSpectrum(spectrum.index),
            spectrum, spectralContext
        );
    }

    spectral::Spectrum ObjectShader::channelEmittance(
        const MaterialShader& shader, const ChannelSpectrum& spectrum, const std::optional<Float4>& prepared,
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        if (spectrum.alone)
        {
            // the compiler registers the light of D65 through it, at the luminance its colour has, or a lamp's, a
            // band's or a measured emission's spectrum at luminance 1
            return spectralContext.colorSpectrum(spectrum.index) * spectrum.scale;
        }
        const auto rgb = prepared ? spectralContext.lightFromColour(*prepared)
                                  : spectralContext.fromRGB(shader.sample(*this, intersection));
        return spectrum.index == ChannelSpectrum::None ? rgb : rgb * spectralContext.colorSpectrum(spectrum.index);
    }

    // The distance after which white light has the absorption colour: a transmittance sample's w (above 0, else 1, as
    // for RGB lengths)
    static Float referenceDistance(const Float4& sample) noexcept
    {
        const auto given = w(sample);
        return given > Zero<Float>() && given < std::numeric_limits<Float>::infinity() ? given : One<Float>();
    }

    spectral::Spectrum ObjectShader::channelAbsorption(
        const MaterialShader& shader, const ChannelSpectrum& spectrum,
        const std::optional<SpectralContext::AbsorptionColour>& prepared, const FacetIntersection& intersection,
        const SpectralContext& spectralContext
    ) const noexcept
    {
        // a branch: a colour beyond the visible is a sensor's alone, and few materials have one
        if (spectrum.beyond != ChannelSpectrum::None && !spectralContext.range.isVisible())
        {
            return invisibleAbsorption(shader, spectrum, intersection, spectralContext);
        }
        // a branch: most channels have no spectrum
        if (spectrum.index == ChannelSpectrum::None)
        {
            return prepared ? spectralContext.absorptionLengthsOfColour(*prepared)
                            : spectralContext.absorptionLengthsFromRGB(shader.sample(*this, intersection));
        }
        return spectralContext.absorptionLengthsOf(
            spectralContext.colorSpectrum(spectrum.index), referenceDistance(shader.sample(*this, intersection))
        );
    }

    spectral::Spectrum ObjectShader::invisibleAbsorption(
        const MaterialShader& shader, const ChannelSpectrum& spectrum, const FacetIntersection& intersection,
        const SpectralContext& spectralContext
    ) const noexcept
    {
        // the share of the light left after the distance, at each wavelength the visible colour's or the other's
        const auto sample = shader.sample(*this, intersection);
        const auto reference = referenceDistance(sample);
        const auto visible = spectrum.index == ChannelSpectrum::None
                                 ? spectral::Spectrum{beerLambertTransmittance(
                                       Float8(reference), spectralContext.absorptionLengthsFromRGB(sample).data
                                   )}
                                 : spectralContext.colorSpectrum(spectrum.index);
        return spectralContext.absorptionLengthsOf(withInvisible(visible, spectrum, spectralContext), reference);
    }

    Float4 ObjectShader::roughnessAt(const Material& at, const FacetIntersection& intersection) const noexcept
    {
        const auto roughness = at.roughness->sample(*this, intersection);
        // branches: few materials have bumps, and most of these hide none
        const auto hidden = at.normal ? at.normal->hiddenSlopes(*this, intersection) : Zero<Float>();
        return hidden > Zero<Float>() ? min(sqrt(multiplyAdd(roughness, roughness, Float4(hidden))), One<Float4>())
                                      : roughness;
    }

    SurfaceShading ObjectShader::shade(
        const SceneIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        if (spectralContext.heat)
        {
            return shadeHeat(
                intersection, spectralContext,
                surfaceHeatAt(intersection, spectralContext.heat->getHeatSurroundings())
            );
        }
        const auto& at = materialAt(intersection);
        auto surface = SurfaceShading{
            channelReflectance(
                *at.diffusion, at.diffusionSpectrum, at.prepared.diffusion, intersection, spectralContext
            ),
            channelReflectance(
                *at.reflectance, at.reflectanceSpectrum, at.prepared.reflectance, intersection, spectralContext
            ),
            channelReflectance(*at.specular, at.specularSpectrum, at.prepared.specular, intersection, spectralContext),
            roughnessAt(at, intersection),
            channelAbsorption(
                *at.transmittance, at.transmittanceSpectrum, at.prepared.transmittance, intersection, spectralContext
            ),
            at.refractionEta->sample(*this, intersection),
            channelEmittance(*at.emittance, at.emittanceSpectrum, at.prepared.emittance, intersection, spectralContext)
        };
        // a branch: few materials have a metalness, and of those most texels none. The metal's share of the diffusion's
        // colour goes over into the F0 (glTF's metallic-roughness model: both lobes linear in it)
        if (const auto metalness = metalnessAt(at, intersection); metalness > Zero<Float>())
        {
            surface.specular = surface.specular * (One<Float>() - metalness) + surface.diffusion * metalness;
            surface.diffusion = surface.diffusion * (One<Float>() - metalness);
        }
        if (at.subsurface)
        {
            if (at.subsurfaceSpectrum.index != ChannelSpectrum::None)
            {
                // a measured tint times the distance in w
                surface.subsurface = spectral::Spectrum{
                    max(spectralContext.colorSpectrum(at.subsurfaceSpectrum.index).data *
                            Float8(w(at.subsurface->sample(*this, intersection))),
                        Zero<Float8>())
                };
            }
            else
            {
                surface.subsurface =
                    at.prepared.subsurface
                        ? spectralContext.fromColour(*at.prepared.subsurface)
                        : spectralContext.meanFreePathsFromRGB(at.subsurface->sample(*this, intersection));
            }
            surface.subsurfaceMethod = at.subsurfaceMethod;
            surface.subsurfaceAnisotropy = at.subsurfaceAnisotropy;
        }
        if (at.translucency)
        {
            surface.translucency = channelReflectance(
                *at.translucency, at.translucencySpectrum, at.prepared.translucency, intersection, spectralContext
            );
            // what a leaf lets through per all that it sends on, each measured (a branch: few materials have both)
            if (at.translucencyWhole != ChannelSpectrum::None)
            {
                surface.translucency = spectral::Spectrum{
                    surface.translucency.data
                    / max(
                        spectralContext.colorSpectrum(at.translucencyWhole).data, Epsilon<spectral::SpectralVector>()
                    )
                };
            }
        }
        if (at.edgeSpectrum != ChannelSpectrum::None)
        {
            const auto beyond = ChannelSpectrum{
                .index = at.edgeSpectrum, .alone = true, .beyond = at.edgeBeyond, .nearInfrared = true,
                .ultraviolet = true
            };
            surface.specularEdge =
                withInvisible(spectralContext.colorSpectrum(at.edgeSpectrum), beyond, spectralContext);
            surface.edged = true;
        }
        // a branch: most materials don't disperse. Nor does an index outside the law's domain (an index of 0 or less
        // at a visible wavelength: a Fresnel reflectance above 1, paths that gain light at every reflection, which the
        // visibility cutoff never ends; the scene model doesn't let them through either)
        if (at.dispersion.disperses() && at.dispersion.keepsIndicesPositive(y(surface.refractionEta)))
        {
            surface.refractionIndices =
                at.dispersion.indicesAt(y(surface.refractionEta), spectralContext.wavelengths);
            // (the law's domain is that of the visible wavelengths: a sensor's others by their indices)
            surface.dispersive =
                spectralContext.range.isVisible() || allTrue(surface.refractionIndices > Zero<Float8>());
        }
        return surface;
    }

    // What a surface that follows the air's daily wave late has of it more than it would have of the air now (W / m^2)
    [[nodiscard]] static Float
    heatOfHoursBefore(const SurfaceHeat& heat, const HeatSurroundings& surroundings) noexcept
    {
        constexpr auto Hours = static_cast<Float>(24);
        constexpr auto Seconds = static_cast<Float>(3600);
        const auto perHour = Two<Float>() * Pi<Float>() / Hours;
        const auto phase = perHour * (surroundings.hour - HeatSurroundings::WarmestHour);
        const auto followed =
            heat.conduction.response(perHour / Seconds, heat.balance.losses(surroundings.air));
        const auto now = std::cos(phase);
        return heat.balance.airLosses(surroundings.air) * surroundings.dailySwing
            * (x(followed) * now + y(followed) * std::sin(phase) - now);
    }

    SurfaceHeat ObjectShader::surfaceHeatAt(
        const SceneIntersection& intersection, const HeatSurroundings& surroundings
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        const auto& given = at.temperature ? *at.temperature : temperature;
        const auto pattern =
            given.pattern ? x(given.pattern->sample(*this, intersection)) * given.span : Zero<Float>();
        SurfaceHeat heat;
        heat.held = given.kelvin && !given.conductance;
        heat.offset = given.kelvin ? Zero<Float>() : pattern;
        heat.balance.air = surroundings.air;
        heat.balance.inside = given.kelvin.value_or(surroundings.air) + (given.kelvin ? pattern : Zero<Float>());
        if (heat.held)
        {
            return heat;
        }
        const auto metalness = metalnessAt(at, intersection);
        heat.balance.convection = surroundings.convection;
        heat.balance.setBuoyancy(y(intersection.smoothedNormal), surroundings.buoyancy);
        heat.conduction = at.heat.conduction;
        heat.balance.conductance = given.kelvin ? given.conductance.value_or(Zero<Float>()) : Zero<Float>();
        heat.balance.emissivity = HeatReflection::of(at.heat, metalness).emissivity;
        heat.power = given.power * surroundings.illuminance;
        // what stays of the air of the hours before (a branch: most scenes have no such course)
        if (surroundings.dailySwing != Zero<Float>() && heat.conduction.conducts())
        {
            heat.power += heatOfHoursBefore(heat, surroundings);
        }
        // a branch: few materials glow
        if (at.heat.wattsPerLumen > Zero<Float>() && surroundings.illuminance > Zero<Float>())
        {
            heat.power += at.heat.wattsPerLumen * surroundings.illuminance
                * max(color::rgbLuminance(at.emittance->sample(*this, intersection)), Zero<Float>());
        }
        return heat;
    }

    SurfaceShading ObjectShader::shadeHeat(
        const SceneIntersection& intersection, const SpectralContext& spectralContext, const SurfaceHeat& surface
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        const auto& heat = *spectralContext.heat;
        const auto roughness = heatRoughness(x(roughnessAt(at, intersection)));
        const auto nothing = spectral::Spectrum::zero();
        const auto all = spectral::Spectrum{One<spectral::SpectralVector>()};
        if (at.heat.refractionIndex)
        {
            const auto clear =
                spectral::Spectrum{spectral::SpectralVector(std::numeric_limits<Float>::infinity())};
            return {
                nothing, all, nothing, Float4(roughness), clear,
                RefractionIndices::refractionEta(One<Float>(), *at.heat.refractionIndex), nothing
            };
        }

        const auto reflection = HeatReflection::of(at.heat, metalnessAt(at, intersection));
        auto shading = SurfaceShading{
            spectral::Spectrum{spectral::SpectralVector(reflection.diffusion)}, all,
            spectral::Spectrum{spectral::SpectralVector(reflection.specular)}, Float4(roughness), nothing,
            at.refractionEta->sample(*this, intersection), heat.excess(surface.temperature(Zero<Float>()))
        };
        shading.specularEdge = spectral::Spectrum{spectral::SpectralVector(reflection.edge)};
        shading.edged = reflection.edged;
        return shading;
    }

    const HeatProperties& ObjectShader::getHeatProperties() const noexcept
    {
        return material.heat;
    }

    void ObjectShader::setHeatProperties(const HeatProperties& value) noexcept
    {
        material.heat = value;
    }

    const ObjectTemperature& ObjectShader::getTemperature() const noexcept
    {
        return temperature;
    }

    void ObjectShader::setTemperature(ObjectTemperature value) noexcept
    {
        temperature = std::move(value);
    }
}
