#include "raytracing/shading/ObjectShader.h"
#include "../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/shaders/ConstShader.h"
#include "raytracing/shading/spectral/wavelengths.h"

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
    }

    const ObjectShader::MaterialShader* ObjectShader::getReflectanceShader() const noexcept
    {
        return material.reflectance.get();
    }

    void ObjectShader::setReflectanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.reflectance = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getSpecularShader() const noexcept
    {
        return material.specular.get();
    }

    void ObjectShader::setSpecularShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.specular = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getRoughnessShader() const noexcept
    {
        return material.roughness.get();
    }

    void ObjectShader::setRoughnessShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.roughness = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getTransmittanceShader() const noexcept
    {
        return material.transmittance.get();
    }

    void ObjectShader::setTransmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.transmittance = std::move(value);
        updateTransmits();
    }

    const ObjectShader::MaterialShader* ObjectShader::getRefractionEtaShader() const noexcept
    {
        return material.refractionEta.get();
    }

    void ObjectShader::setRefractionEtaShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.refractionEta = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getEmittanceShader() const noexcept
    {
        return material.emittance.get();
    }

    void ObjectShader::setEmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.emittance = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getSubsurfaceShader() const noexcept
    {
        return material.subsurface.get();
    }

    void ObjectShader::setSubsurfaceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.subsurface = std::move(value);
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

    const ObjectShader::MaterialShader* ObjectShader::getTranslucencyShader() const noexcept
    {
        return material.translucency.get();
    }

    void ObjectShader::setTranslucencyShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        material.translucency = std::move(value);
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
        updateTransmits();
    }

    const std::vector<ObjectShader::Material>& ObjectShader::getOperandMaterials() const noexcept
    {
        return operandMaterials;
    }

    void ObjectShader::setOperandMaterials(std::vector<Material> value) noexcept
    {
        operandMaterials = std::move(value);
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

    Float4 ObjectShader::sampleDiffusion(const FacetIntersection& intersection) const noexcept
    {
        const auto& at = materialAt(intersection);
        // a spectrum's colour multiplies a product's RGB (1 elsewhere: the same value)
        return at.diffusion->sample(*this, intersection) * at.diffusionSpectrum.rgb;
    }

    spectral::Spectrum ObjectShader::reflectanceAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        return channelReflectance(*at.reflectance, at.reflectanceSpectrum, intersection, spectralContext);
    }

    spectral::Spectrum ObjectShader::diffusionAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        return channelReflectance(*at.diffusion, at.diffusionSpectrum, intersection, spectralContext);
    }

    spectral::Spectrum ObjectShader::absorptionLengthsAt(
        const FacetIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        return channelAbsorption(*at.transmittance, at.transmittanceSpectrum, intersection, spectralContext);
    }

    spectral::Spectrum ObjectShader::channelReflectance(
        const MaterialShader& shader, const ChannelSpectrum& spectrum, const FacetIntersection& intersection,
        const SpectralContext& spectralContext
    ) const noexcept
    {
        // a branch: most channels have no spectrum, and a measured one alone samples no shader
        if (spectrum.index == ChannelSpectrum::None)
        {
            return spectralContext.reflectanceFromRGB(shader.sample(*this, intersection));
        }
        if (spectrum.alone)
        {
            return spectralContext.colorSpectrum(spectrum.index);
        }
        return spectralContext.reflectanceFromRGB(shader.sample(*this, intersection))
               * spectralContext.colorSpectrum(spectrum.index);
    }

    spectral::Spectrum ObjectShader::channelEmittance(
        const MaterialShader& shader, const ChannelSpectrum& spectrum, const FacetIntersection& intersection,
        const SpectralContext& spectralContext
    ) const noexcept
    {
        if (spectrum.index == ChannelSpectrum::None)
        {
            return spectralContext.fromRGB(shader.sample(*this, intersection));
        }
        if (spectrum.alone)
        {
            // the compiler registers the light of D65 through it, at the luminance its colour has
            return spectralContext.colorSpectrum(spectrum.index);
        }
        return spectralContext.fromRGB(shader.sample(*this, intersection))
               * spectralContext.colorSpectrum(spectrum.index);
    }

    spectral::Spectrum ObjectShader::channelAbsorption(
        const MaterialShader& shader, const ChannelSpectrum& spectrum, const FacetIntersection& intersection,
        const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto lengths = shader.sample(*this, intersection);
        // a branch: most channels have no spectrum
        if (spectrum.index == ChannelSpectrum::None)
        {
            return spectralContext.absorptionLengthsFromRGB(lengths);
        }
        // the colour white light has after the distance (above 0, else 1, as for RGB lengths)
        const auto given = w(lengths);
        const auto reference =
            given > Zero<Float>() && given < std::numeric_limits<Float>::infinity() ? given : One<Float>();
        return spectralContext.absorptionLengthsOf(spectralContext.colorSpectrum(spectrum.index), reference);
    }

    SurfaceShading ObjectShader::shade(
        const SceneIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto& at = materialAt(intersection);
        auto surface = SurfaceShading{
            channelReflectance(*at.diffusion, at.diffusionSpectrum, intersection, spectralContext),
            channelReflectance(*at.reflectance, at.reflectanceSpectrum, intersection, spectralContext),
            channelReflectance(*at.specular, at.specularSpectrum, intersection, spectralContext),
            at.roughness->sample(*this, intersection),
            channelAbsorption(*at.transmittance, at.transmittanceSpectrum, intersection, spectralContext),
            at.refractionEta->sample(*this, intersection),
            channelEmittance(*at.emittance, at.emittanceSpectrum, intersection, spectralContext)
        };
        if (at.subsurface)
        {
            const auto lengths = at.subsurface->sample(*this, intersection);
            if (at.subsurfaceSpectrum.index == ChannelSpectrum::None)
            {
                surface.subsurface = spectralContext.meanFreePathsFromRGB(lengths);
            }
            else
            {
                // a measured tint times the distance in w
                surface.subsurface = spectral::Spectrum{
                    max(spectralContext.colorSpectrum(at.subsurfaceSpectrum.index).data * Float8(w(lengths)),
                        Zero<Float8>())
                };
            }
            surface.subsurfaceMethod = at.subsurfaceMethod;
            surface.subsurfaceAnisotropy = at.subsurfaceAnisotropy;
        }
        if (at.translucency)
        {
            surface.translucency =
                channelReflectance(*at.translucency, at.translucencySpectrum, intersection, spectralContext);
        }
        if (at.edgeSpectrum != ChannelSpectrum::None)
        {
            surface.specularEdge = spectralContext.colorSpectrum(at.edgeSpectrum);
            surface.edged = true;
        }
        return surface;
    }
}
