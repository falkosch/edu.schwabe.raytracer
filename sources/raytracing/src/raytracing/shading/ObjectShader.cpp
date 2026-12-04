#include "raytracing/shading/ObjectShader.h"
#include "../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer
{
    ObjectShader::ObjectShader() noexcept
        : ObjectGeometry(), textureMatrix(), textureTransformInfo(), diffusionShader(), reflectanceShader(),
          specularShader(), roughnessShader(), transmittanceShader(), refractionEtaShader(), emittanceShader()
    {
        resetTextureMatrix();
    }

    ObjectShader::~ObjectShader() = default;

    const ObjectShader::MaterialShader* ObjectShader::getDiffusionShader() const noexcept
    {
        return diffusionShader.get();
    }

    void ObjectShader::setDiffusionShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        diffusionShader = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getReflectanceShader() const noexcept
    {
        return reflectanceShader.get();
    }

    void ObjectShader::setReflectanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        reflectanceShader = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getSpecularShader() const noexcept
    {
        return specularShader.get();
    }

    void ObjectShader::setSpecularShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        specularShader = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getRoughnessShader() const noexcept
    {
        return roughnessShader.get();
    }

    void ObjectShader::setRoughnessShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        roughnessShader = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getTransmittanceShader() const noexcept
    {
        return transmittanceShader.get();
    }

    void ObjectShader::setTransmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        transmittanceShader = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getRefractionEtaShader() const noexcept
    {
        return refractionEtaShader.get();
    }

    void ObjectShader::setRefractionEtaShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        refractionEtaShader = std::move(value);
    }

    const ObjectShader::MaterialShader* ObjectShader::getEmittanceShader() const noexcept
    {
        return emittanceShader.get();
    }

    void ObjectShader::setEmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept
    {
        emittanceShader = std::move(value);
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

    Float4 ObjectShader::sampleTransmittance(const FacetIntersection& intersection) const noexcept
    {
        return transmittanceShader->sample(*this, intersection);
    }

    Float4 ObjectShader::sampleRefractionEta(const FacetIntersection& intersection) const noexcept
    {
        return refractionEtaShader->sample(*this, intersection);
    }

    Float4 ObjectShader::sampleReflectance(const FacetIntersection& intersection) const noexcept
    {
        return reflectanceShader->sample(*this, intersection);
    }

    bool ObjectShader::emitsAt(const FacetIntersection& intersection) const noexcept
    {
        return anyTrue3(emittanceShader->sample(*this, intersection) > Zero<Float4>());
    }

    Float4 ObjectShader::sampleDiffusion(const FacetIntersection& intersection) const noexcept
    {
        return diffusionShader->sample(*this, intersection);
    }

    SurfaceShading ObjectShader::shade(
        const SceneIntersection& intersection, const SpectralContext& spectralContext
    ) const noexcept
    {
        return {
            spectralContext.reflectanceFromRGB(diffusionShader->sample(*this, intersection)),
            spectralContext.reflectanceFromRGB(reflectanceShader->sample(*this, intersection)),
            spectralContext.reflectanceFromRGB(specularShader->sample(*this, intersection)),
            roughnessShader->sample(*this, intersection),
            spectralContext.absorptionLengthsFromRGB(transmittanceShader->sample(*this, intersection)),
            refractionEtaShader->sample(*this, intersection),
            spectralContext.fromRGB(emittanceShader->sample(*this, intersection))
        };
    }
}
