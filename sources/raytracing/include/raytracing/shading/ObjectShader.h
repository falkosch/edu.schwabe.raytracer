#pragma once

#include "../geometry/SceneGeometry.h"

#include "SceneShader.h"
#include "SurfaceShading.h"
#include "TextureTransformInfo.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class ObjectShader : public ObjectGeometry, public Shader<SceneShader, SceneIntersection, SurfaceShading>
    {
    public:
        using MaterialShader = Shader<ObjectShader, FacetIntersection, Float4>;

        // A material's channels, each set: the object's own, or one that operands of its CSG form name
        // (FacetIntersection::material)
        struct Material
        {
            std::unique_ptr<const MaterialShader> diffusion;
            std::unique_ptr<const MaterialShader> reflectance;
            std::unique_ptr<const MaterialShader> specular;
            std::unique_ptr<const MaterialShader> roughness;
            std::unique_ptr<const MaterialShader> transmittance;
            std::unique_ptr<const MaterialShader> refractionEta;
            std::unique_ptr<const MaterialShader> emittance;
            // the mean free paths of subsurface scattering (RGB, scene units); may be null: none
            std::unique_ptr<const MaterialShader> subsurface;
        };

        ObjectShader() noexcept;

        ~ObjectShader() override;

        [[nodiscard]] const MaterialShader* getDiffusionShader() const noexcept;
        void setDiffusionShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getReflectanceShader() const noexcept;
        void setReflectanceShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getSpecularShader() const noexcept;
        void setSpecularShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getRoughnessShader() const noexcept;
        void setRoughnessShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getTransmittanceShader() const noexcept;
        void setTransmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getRefractionEtaShader() const noexcept;
        void setRefractionEtaShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getEmittanceShader() const noexcept;
        void setEmittanceShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] const MaterialShader* getSubsurfaceShader() const noexcept;
        void setSubsurfaceShader(std::unique_ptr<const MaterialShader> value) noexcept;

        // All of its own channels at once
        void setMaterial(Material value) noexcept;

        // The materials that operands of its CSG form name, the first as 1: the channels sampled at a hit are its
        // material's (FacetIntersection::material), its own where that is 0 or beyond these
        [[nodiscard]] const std::vector<Material>& getOperandMaterials() const noexcept;
        void setOperandMaterials(std::vector<Material> value) noexcept;

        // The emissive object of an area light (a sphere light's sphere, LightInfo::radius, or a box light's box,
        // LightInfo::halfExtents), or nullptr: glossy reflections get the light by its highlight and see the object
        // only weighed against the light's shadow rays (multiple importance sampling)
        [[nodiscard]] bool isLightEmitter() const noexcept;
        [[nodiscard]] const LightInfo* getEmittedLight() const noexcept;
        void setLightEmitter(const LightInfo* light) noexcept;

        void resetTextureMatrix() noexcept;

        void rotateTexture(Float angle) noexcept;

        void translateTexture(const Float2& translation) noexcept;

        void scaleTexture(const Float2& scale) noexcept;

        [[nodiscard]] SurfaceShading
        sample(const SceneShader& sceneShader, const SceneIntersection& intersection) const noexcept override;

        [[nodiscard]] SurfaceShading
        shade(const SceneIntersection& intersection, const SpectralContext& spectralContext) const noexcept;

        // The transmittance (RGB absorption lengths, zero for opaque surfaces), the refraction indices and the
        // reflectance (the specular lobe's weight) at the intersection alone, without the other channels of shade():
        // what a shadow ray needs to pass the object, with the diffusion below
        [[nodiscard]] Float4 sampleTransmittance(const FacetIntersection& intersection) const noexcept;
        [[nodiscard]] Float4 sampleRefractionEta(const FacetIntersection& intersection) const noexcept;
        [[nodiscard]] Float4 sampleReflectance(const FacetIntersection& intersection) const noexcept;

        // Whether the intersection emits light (an emittance above 0): a light's emitter is the light only there
        [[nodiscard]] bool emitsAt(const FacetIntersection& intersection) const noexcept;

        // The diffusion's RGB at the intersection, before shade() takes it to a context's wavelengths: the denoiser's
        // albedo guide, the same for every hero wavelength
        [[nodiscard]] Float4 sampleDiffusion(const FacetIntersection& intersection) const noexcept;

    protected:
        MFloat4x4 textureMatrix;

        TextureTransformInfo textureTransformInfo;

        Material material;
        std::vector<Material> operandMaterials;

        const LightInfo* emittedLight{};

        void updateTextureMatrix() noexcept;

        // The material of the hit
        [[nodiscard]] const Material& materialAt(const FacetIntersection& intersection) const noexcept;
    };
}
