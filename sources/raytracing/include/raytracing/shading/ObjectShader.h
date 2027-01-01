#pragma once

#include "../geometry/SceneGeometry.h"

#include "SceneShader.h"
#include "SpectralContext.h"
#include "SurfaceShading.h"
#include "TextureTransformInfo.h"
#include "brdf/ThinFilm.h"
#include "heat/HeatProperties.h"
#include "heat/HeatSurroundings.h"
#include "heat/ObjectTemperature.h"
#include "heat/SurfaceHeat.h"
#include "shaders/NormalShader.h"
#include "spectral/Dispersion.h"

#include <memory>
#include <optional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    class ObjectShader : public ObjectGeometry, public Shader<SceneShader, SceneIntersection, SurfaceShading>
    {
    public:
        using MaterialShader = Shader<ObjectShader, FacetIntersection, Float4>;

        // A channel's measured spectrum (a colour picked as a spectrum): its index in the scene's colour spectra
        // (SceneShader::addColorSpectrum, SpectralContext::colorSpectra), None for a channel of RGB alone. Alone, the
        // channel is that spectrum at the context's wavelengths (its shader gives the spectrum's colour under D65, for
        // what takes RGB); otherwise the spectrum multiplies the shader's value as the channel upsamples it (a texture
        // times a spectrum), and rgb is the spectrum's colour, which multiplies the shader's RGB (sampleDiffusion). An
        // emittance alone takes its spectrum times scale (an emissive material's brightness, which its shader's colour
        // has too).
        // Beyond the visible a reflectance or an absorption colour goes on as it ends, but where the material says
        // otherwise: beyond is another of the scene's colour spectra, which takes its place in the near infrared, the
        // ultraviolet or both (spectral::nearInfraredShare, ultravioletShare). Sensors alone see it: the observer's
        // contexts don't ask for it
        struct ChannelSpectrum
        {
            static constexpr UInt_32 None = ~UInt_32{};

            UInt_32 index{None};
            bool alone{};
            Float4 rgb{One<Float4>()};
            Float scale{One<Float>()};
            UInt_32 beyond{None};
            bool nearInfrared{};
            bool ultraviolet{};
        };

        // The upsampling of a material's constant channels (a ConstShader's RGB), prepared as the material is set
        // (spectral::reflectanceColour, unboundedColour, SpectralContext::absorptionColourOf): a hit evaluates their
        // spectra without the tables' lookup (10 of the upsampling's 12 ns; the Scattering scene took 3.6 % less CPU
        // time). None for a channel that varies (a texture); a measured spectrum multiplies it as it does the RGB's
        // spectrum.
        struct PreparedChannels
        {
            // reflectance colours
            std::optional<Float4> diffusion;
            std::optional<Float4> reflectance;
            std::optional<Float4> specular;
            std::optional<Float4> translucency;
            // unbounded colours: the emittance as a light, the mean free paths
            std::optional<Float4> emittance;
            std::optional<Float4> subsurface;
            std::optional<SpectralContext::AbsorptionColour> transmittance;
            // whether any of the channels samples an image (Shader::samplesImage)
            bool samplesImages{};
            // whether any of them takes the ray's width at a hit (Shader::takesWidth)
            bool takesWidth{};
            // about how much of a lamp's light the surface bends or mirrors as a whole (causticStrength): 1 where it
            // may let light through, a smooth surface's F0 where its roughness is constant, else 0
            Float causticStrength{};
        };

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
            // how the light scatters over them, and a random walk's anisotropy (SurfaceShading)
            SubsurfaceMethod subsurfaceMethod{SubsurfaceMethod::Profile};
            Float subsurfaceAnisotropy{};
            // the share of the diffuse light that a thin surface sends to its other side (RGB); may be null: none
            std::unique_ptr<const MaterialShader> translucency;
            // the measured spectra of the channels that take one: the reflectances (as they are) and the emittance (as
            // the light of D65 through them, as RGB lights are)
            ChannelSpectrum diffusionSpectrum;
            ChannelSpectrum reflectanceSpectrum;
            ChannelSpectrum specularSpectrum;
            ChannelSpectrum emittanceSpectrum;
            ChannelSpectrum translucencySpectrum;
            // A thin surface with a measured spectrum for either side (a leaf's reflectance and transmittance): the
            // colour spectrum of all that it sends on, the diffusion's, of which the translucency's spectrum, then what
            // it lets through, is a part: the translucency is their ratio at the context's wavelengths, each the mean
            // over its tent (a table of the share would be the mean of a ratio: 11 % off for a leaf's transmittance
            // at 690 nm, where both rise steeply). None: the translucency's spectrum is the share itself
            UInt_32 translucencyWhole{ChannelSpectrum::None};
            // A measured absorption colour: what white light has left after the reference distance in the
            // transmittance's w, which gives the lengths per wavelength (SpectralContext::absorptionLengthsOf); and a
            // measured scattering tint, which the distance in the subsurface channel's w scales to the mean free
            // paths. Both alone (the shaders' RGB lengths for what takes RGB: mayTransmit), None for RGB lengths
            ChannelSpectrum transmittanceSpectrum;
            ChannelSpectrum subsurfaceSpectrum;
            // A measured metal's reflectance at F82-tint's edge (SpecularFresnel::EdgeCosine) as a colour spectrum's
            // index, the specular channel its F0: its Fresnel reflectance meets the exact equations' there; None for
            // Schlick's curve of the specular channel
            UInt_32 edgeSpectrum{ChannelSpectrum::None};
            // The same beyond the visible, where the specular channel's spectrum has one there
            // (ChannelSpectrum::beyond)
            UInt_32 edgeBeyond{ChannelSpectrum::None};
            // How a dielectric's refraction index varies with the wavelength around the refractionEta channel's (none:
            // one index at every wavelength)
            spectral::Dispersion dispersion;
            // A thin film on a dielectric's surface: its thickness (nanometres, the sample's x; none where it is 0 or
            // below) and its refraction index. May be null: none
            std::unique_ptr<const MaterialShader> filmThickness;
            Float filmIndex{One<Float>()};
            // How much of the surface is a metal of the diffusion's colour, 0 to 1 (the sample's x; glTF's metalness):
            // that share of the diffusion becomes the specular channel's F0 in place of diffuse light. May be null:
            // none
            std::unique_ptr<const MaterialShader> metalness;
            // The normal that light meets at a hit in place of the smoothed one (a unit vector in the scene, w 0;
            // bendNormal): bumps from the height that another channel gives (BumpShader). What of them a ray is too
            // wide to see roughens the surface, where the shader knows it. May be null: the surface's
            std::unique_ptr<const NormalShader> normal;
            // How it emits and reflects heat, for a thermal camera, and the temperature of the surface it covers, where
            // that isn't the object's (ObjectShader::setTemperature)
            HeatProperties heat;
            std::optional<ObjectTemperature> temperature;
            // what the ObjectShader prepares of the channels above as it takes the material (ignored where it is given)
            PreparedChannels prepared;
        };

        // An object of a scattering group, and which of its materials is the group's medium (0: its own, from 1: one
        // its form's operands name), resolved as the group is built (getGroupMaterial): a probe ray or a walk crosses
        // every member, without a cast or a search per crossing
        struct ScatteringMember
        {
            const ObjectGeometry* object{};
            UInt_32 material{};
        };

        // Objects of one scattering medium (pieces of jade that touch): the light that enters one of them leaves
        // through any of them
        using ScatteringGroup = std::vector<ScatteringMember>;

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

        // The spectrum of its own material's emittance (setMaterial)
        [[nodiscard]] const ChannelSpectrum& getEmittanceSpectrum() const noexcept;

        [[nodiscard]] const MaterialShader* getSubsurfaceShader() const noexcept;
        void setSubsurfaceShader(std::unique_ptr<const MaterialShader> value) noexcept;

        [[nodiscard]] SubsurfaceMethod getSubsurfaceMethod() const noexcept;
        void setSubsurfaceMethod(SubsurfaceMethod value) noexcept;

        [[nodiscard]] Float getSubsurfaceAnisotropy() const noexcept;
        void setSubsurfaceAnisotropy(Float value) noexcept;

        [[nodiscard]] const MaterialShader* getTranslucencyShader() const noexcept;
        void setTranslucencyShader(std::unique_ptr<const MaterialShader> value) noexcept;

        // How its own material's refraction index varies with the wavelength
        [[nodiscard]] const spectral::Dispersion& getDispersion() const noexcept;
        void setDispersion(const spectral::Dispersion& value) noexcept;

        // The thin film on its own material's surface (Material::filmThickness): its thickness in nanometres and its index
        [[nodiscard]] const MaterialShader* getFilmThicknessShader() const noexcept;
        void setFilm(std::unique_ptr<const MaterialShader> thickness, Float index) noexcept;
        [[nodiscard]] Float getFilmIndex() const noexcept;

        // How much of its own material's surface is a metal of the diffusion's colour (Material::metalness)
        [[nodiscard]] const MaterialShader* getMetalnessShader() const noexcept;
        void setMetalnessShader(std::unique_ptr<const MaterialShader> value) noexcept;

        // How its own material emits and reflects heat
        [[nodiscard]] const HeatProperties& getHeatProperties() const noexcept;
        void setHeatProperties(const HeatProperties& value) noexcept;

        // The objects that share the scattering medium of one of its materials (0: its own, from 1: those its form's
        // operands name, FacetIntersection::material; its own beyond them), itself among them; nullptr where it
        // scatters alone. Setting the operand materials keeps the groups of those that stay.
        [[nodiscard]] const ScatteringGroup* getScatteringGroup(ASizeT material = 0) const noexcept;
        void setScatteringGroup(std::shared_ptr<const ScatteringGroup> value, ASizeT material = 0);

        // Which of its materials has the group: 0 its own (also where none has). A search, for where a group is built
        // (ScatteringMember::material), not for the rays
        [[nodiscard]] UInt_32 getGroupMaterial(const ScatteringGroup& group) const noexcept;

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

        // What it glows by for a thermal camera; the glowing object of a light too (a lamp's glass, not its light)
        [[nodiscard]] const ObjectTemperature& getTemperature() const noexcept;
        void setTemperature(ObjectTemperature value) noexcept;

        // What the temperature at the intersection comes from, but for the light: the material's or else the object's
        // temperature with its pattern, the surroundings' air and what the surface glows by
        [[nodiscard]] SurfaceHeat
        surfaceHeatAt(const SceneIntersection& intersection, const HeatSurroundings& surroundings) const noexcept;

        // shade() for a thermal camera's context: how the surface reflects heat, and as its emittance what a blackbody
        // of its temperature without the light's warmth emits above the air's (what it doesn't reflect of that is what
        // it emits, Raytracer::traceSurface); nothing for a material that heat passes
        [[nodiscard]] SurfaceShading shadeHeat(
            const SceneIntersection& intersection, const SpectralContext& spectralContext, const SurfaceHeat& surface
        ) const noexcept;

        void resetTextureMatrix() noexcept;

        void rotateTexture(Float angle) noexcept;

        void translateTexture(const Float2& translation) noexcept;

        void scaleTexture(const Float2& scale) noexcept;

        [[nodiscard]] SurfaceShading
        sample(const SceneShader& sceneShader, const SceneIntersection& intersection) const noexcept override;

        [[nodiscard]] SurfaceShading
        shade(const SceneIntersection& intersection, const SpectralContext& spectralContext) const noexcept;

        // The transmittance (RGB absorption lengths, zero for opaque surfaces) and the refraction indices at the
        // intersection alone, without the other channels of shade(): what a shadow ray needs to pass the object, with
        // the reflectance and the diffusion below
        [[nodiscard]] Float4 sampleTransmittance(const FacetIntersection& intersection) const noexcept;
        [[nodiscard]] Float4 sampleRefractionEta(const FacetIntersection& intersection) const noexcept;

        // The reflectance (the specular lobe's weight) and the diffusion at the intersection at the context's
        // wavelengths, as shade() takes them (with their measured spectra): what a shadow ray needs to pass the object
        [[nodiscard]] spectral::Spectrum
        reflectanceAt(const FacetIntersection& intersection, const SpectralContext& spectralContext) const noexcept;
        [[nodiscard]] spectral::Spectrum
        diffusionAt(const FacetIntersection& intersection, const SpectralContext& spectralContext) const noexcept;

        // The absorption lengths at the intersection at the context's wavelengths, as shade() takes them (the
        // transmittance's RGB lengths upsampled, or its measured absorption colour's): for a shadow ray's chord
        [[nodiscard]] spectral::Spectrum absorptionLengthsAt(
            const FacetIntersection& intersection, const SpectralContext& spectralContext
        ) const noexcept;

        // The thin film at the intersection at the context's wavelengths (none where the material has none or its
        // thickness is 0 there). Apart from shade(): only a transmissive surface asks for it, a camera ray's hit and a
        // shadow ray's alike (a film in every hit's SurfaceShading took the Cornell box 2 % more CPU time)
        [[nodiscard]] std::optional<brdf::ThinFilm>
        filmAt(const FacetIntersection& intersection, const SpectralContext& spectralContext) const noexcept;

        // Whether any of its materials may let light through: a transmittance channel other than a constant without
        // absorption lengths (none in x, y, z). A shadow ray's occluder that can't blocks it without a sample.
        [[nodiscard]] bool mayTransmit() const noexcept;

        // Whether the light of a lamp goes on from the intersection as caustics: glass, and smooth surfaces that mirror
        // (up to MirrorRoughness, constant); rougher ones have it by their highlight
        [[nodiscard]] bool castsCaustics(const FacetIntersection& intersection) const noexcept;

        // The most of the light that any of its materials sends on that way, about, in [0, 1]; 0: it casts none
        [[nodiscard]] Float causticStrength() const noexcept;

        // Whether the intersection emits light (an emittance above 0): a light's emitter is the light only there
        [[nodiscard]] bool emitsAt(const FacetIntersection& intersection) const noexcept;

        // Whether the material at the intersection samples images, which take its texture footprint
        [[nodiscard]] bool samplesImagesAt(const FacetIntersection& intersection) const noexcept;

        // Whether any of its materials does
        [[nodiscard]] bool samplesImages() const noexcept;

        // Whether the material at the intersection takes the ray's width there (FacetIntersection::width)
        [[nodiscard]] bool takesWidthAt(const FacetIntersection& intersection) const noexcept;

        // Whether any of its materials does
        [[nodiscard]] bool takesWidth() const noexcept override;

        // Gives the hit of a ray of the direction the normal of its material's normal channel, where it has one
        // (SceneIntersection::bend): the one place that samples it. Before the other channels, which may take the
        // normal (snow on what is level), once per hit that is shaded or sends light on, not part of the intersection
        // tests
        void bendNormal(SceneIntersection& hit, const Float4& direction) const noexcept;

        // The diffusion's RGB at the intersection (a measured spectrum's colour under D65; what the metalness leaves of
        // it), before shade() takes it to
        // a context's wavelengths: the denoiser's albedo guide, the same for every hero wavelength
        [[nodiscard]] Float4 sampleDiffusion(const FacetIntersection& intersection) const noexcept;

    protected:
        MFloat4x4 textureMatrix;

        TextureTransformInfo textureTransformInfo;

        Material material;
        std::vector<Material> operandMaterials;

        ObjectTemperature temperature;

        const LightInfo* emittedLight{};
        // mayTransmit, from the materials' transmittance channels as they are set
        bool transmits{};
        std::shared_ptr<const ScatteringGroup> scatteringGroup;
        // the operand materials' groups, as far as one was set
        std::vector<std::shared_ptr<const ScatteringGroup>> operandScatteringGroups;

        void updateTextureMatrix() noexcept;

        void updateTransmits() noexcept;

        // The material of the hit
        [[nodiscard]] const Material& materialAt(const FacetIntersection& intersection) const noexcept;

        // The roughness there with that of the bumps that the ray is too wide to see (NormalShader::hiddenSlopes)
        [[nodiscard]] Float4 roughnessAt(const Material& at, const FacetIntersection& intersection) const noexcept;

        // A material's metalness at the intersection, 0 to 1 (0 without the channel, and where it is no number)
        [[nodiscard]] Float metalnessAt(const Material& at, const FacetIntersection& intersection) const noexcept;

        // A reflectance channel (diffusion, reflectance, specular, translucency) or the emittance at the context's
        // wavelengths: the shader's RGB upsampled (its prepared colour where it is constant), its measured spectrum
        // alone or times that
        [[nodiscard]] spectral::Spectrum channelReflectance(
            const MaterialShader& shader, const ChannelSpectrum& spectrum, const std::optional<Float4>& prepared,
            const FacetIntersection& intersection, const SpectralContext& spectralContext
        ) const noexcept;
        [[nodiscard]] spectral::Spectrum channelEmittance(
            const MaterialShader& shader, const ChannelSpectrum& spectrum, const std::optional<Float4>& prepared,
            const FacetIntersection& intersection, const SpectralContext& spectralContext
        ) const noexcept;
        // The absorption lengths of a transmittance channel at the context's wavelengths: its RGB lengths upsampled
        // (prepared where they are constant), or those of its measured absorption colour after the distance in its w
        [[nodiscard]] spectral::Spectrum channelAbsorption(
            const MaterialShader& shader, const ChannelSpectrum& spectrum,
            const std::optional<SpectralContext::AbsorptionColour>& prepared, const FacetIntersection& intersection,
            const SpectralContext& spectralContext
        ) const noexcept;
        // The same with the channel's colour beyond the visible
        [[nodiscard]] spectral::Spectrum invisibleAbsorption(
            const MaterialShader& shader, const ChannelSpectrum& spectrum, const FacetIntersection& intersection,
            const SpectralContext& spectralContext
        ) const noexcept;
    };
}
