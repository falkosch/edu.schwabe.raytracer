#pragma once

#include "CompiledFogForm.h"
#include "CompiledLandscape.h"
#include "CompiledPlants.h"
#include "CompiledTree.h"
#include "CompiledObjectInfo.h"
#include "CompiledSea.h"
#include "CompiledSky.h"
#include "CompiledWater.h"
#include "GlowingForm.h"
#include "NoiseKind.h"
#include "PlantFate.h"
#include "SceneModel.h"
#include "form_compilation.h"
#include "ObjectsFootprint.h"

#include <raytracing/common/noise/NoiseGenerator.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/fog/WispNoise.h>
#include <raytracing/shading/sky/PlacedStars.h>
#include <raytracing/shading/sky/clouds/CloudLayer.h>

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // Turns the scene model into the raytracer's scene and keeps it in step with the model's edits. The scene holds
    // the glowing objects of the sphere, box and spot lights first (in the lights' order), then the model's objects. A
    // spot's is its opening (a disc or a flat box) or its housing (a capped cone, a truncated pyramid or a loft mesh),
    // glowing from its top cap.
    class SceneCompiler
    {
    public:
        SceneCompiler(raytracer::Scene& scene, raytracer::Resources& resources);

        ~SceneCompiler();

        SceneCompiler(const SceneCompiler&) = delete;
        SceneCompiler& operator=(const SceneCompiler&) = delete;

        // Brings the raytracer's scene to the model. Where the model's structure differs from the one applied last
        // (other objects, names, forms, light types), it rebuilds the scene; otherwise it changes the lights, the
        // objects' placements, materials and texture transforms, the ambient light and the background in place, and
        // updates the scene graph for what moved (the camera is the UI's), and groups the objects of one scattering
        // medium anew (ObjectShader::setScatteringGroup). Call it where nothing renders the scene: in
        // work enqueued with Raytracer::enqueueWork, or before rendering starts. Missing mesh files leave their objects
        // out, missing textures sample grey; both are logged.
        void apply(const SceneModel& model);

        // The same without a copy of the model: the compiler keeps the shared one to compare the next with. quick: for
        // an edit that others follow at once, as while a slider is dragged: landscapes get rougher meshes
        // (quickCoarseness), which the same model applied without it replaces
        void apply(std::shared_ptr<const SceneModel> shared, bool quick = false);

        // Whether the raytracer's scene of the model would be another one with quick
        [[nodiscard]] static bool hasQuickForms(const SceneModel& model) noexcept;

        // What the scene knows of the model's objects as applied last, by index; safe to call from any thread
        [[nodiscard]] std::vector<CompiledObjectInfo> objectInfos() const;

        // Their bounds alone, none for an infinite object or one that wasn't compiled (without a copy of the mesh
        // files' materials, for what asks at every frame); safe to call from any thread
        [[nodiscard]] std::vector<std::optional<primitives::AxisAlignedBoundingBox>> objectBounds() const;

        // The same of one object (not compiled where the index is out of range); safe to call from any thread
        [[nodiscard]] CompiledObjectInfo objectInfo(ASizeT index) const;

        // What the scene knows of the glowing objects of the model's lights as applied last, by the lights' index (not
        // compiled for point and directional lights, which have none), and of their gobos; safe to call from any thread
        [[nodiscard]] std::vector<CompiledObjectInfo> lightInfos() const;

        [[nodiscard]] CompiledObjectInfo lightInfo(ASizeT index) const;

        // The bounds of the model's fogs, by index (infinite: everywhere or all behind a plane; not compiled where a
        // fog's form is no solid); safe to call from any thread
        [[nodiscard]] std::vector<CompiledObjectInfo> fogInfos() const;

        [[nodiscard]] CompiledObjectInfo fogInfo(ASizeT index) const;

        // How bright the environment background as applied last lights a white surface facing up (+y), without shadows:
        // the luminance of its irradiance over pi, in the units of the lights' brightness; 0 without an environment.
        // Safe to call from any thread
        [[nodiscard]] Float environmentLight() const;

        // The luminance of the sky's stars as applied last, averaged over all directions: what a white surface among
        // them, without air and shadows, is lit to; 0 without stars. Safe to call from any thread
        [[nodiscard]] Float starLight() const;

        // The share of the first sun's light that the sky's clouds as applied last let through on average (while it is
        // below the horizon, of light from straight above); 1 without clouds. Safe to call from any thread
        [[nodiscard]] Float throughClouds() const;

        // An open sky's apparent temperature at the zenith (degrees Celsius): the given one, a clear sky's, 40 degrees
        // below the air's, over a physical sky, before which its clouds shine as they are, space's 2.7 K over one
        // without air, or none
        [[nodiscard]] static std::optional<Float>
        skyTemperature(const HeatModel& heat, const BackgroundModel& background) noexcept;

        // The air's pressure (kPa): the given one, none under a sky without air, else the Earth's
        [[nodiscard]] static Float airPressure(const HeatModel& heat, const BackgroundModel& background) noexcept;

        // The temperature that the objects' heat counts from (degrees Celsius): the air's, or in space without any that
        // of a grey ball in the suns' light (6 degrees at the Earth's distance)
        [[nodiscard]] static Float airTemperature(const HeatModel& heat, const BackgroundModel& background);

        // The lux under which a white surface shows as white: the given ones, those of a physical sky's exposure, with
        // air or with suns, or 500
        [[nodiscard]] static Float
        whiteIlluminance(const HeatModel& heat, const BackgroundModel& background) noexcept;

        // How bright the ambient light as applied last lights a white surface: its brightness, or what it takes of the
        // background's mean radiance where it follows that. Safe to call from any thread
        [[nodiscard]] Float ambientLight() const;

    private:
        using MaterialShader = raytracer::ObjectShader::MaterialShader;

        raytracer::Scene* scene;
        raytracer::Resources* resources;

        // Whether the model being applied is one of several that follow each other quickly
        bool quickly{};
        // How many of its scene's units a metre has (HeatModel::unitsPerMeter)
        Float unitsPerMeter{One<Float>()};

        // By the model's objects (nullptr where an object wasn't compiled) and lights (emitters: nullptr for point and
        // directional lights)
        std::vector<raytracer::SceneObject*> objects;
        std::vector<raytracer::LightInfo*> lights;
        std::vector<raytracer::SceneObject*> emitters;
        // per light: the form of its glowing object where the light has none, which the object borrows
        std::vector<std::optional<GlowingForm>> glowForms;
        // A sky's suns, moons and planets, the scene's last lights (skyLightCount): as they are now, and those in the
        // scene
        std::vector<raytracer::LightInfo> skyLightInfos;
        // The moons and planets of the sky, for what a thermal camera sees of them; null without any
        std::shared_ptr<const raytracer::sky::Heavens> skyBodies;
        std::vector<raytracer::LightInfo*> skyLights;

        // By the model's objects: the shaders that their shaders sample without owning them (products). They live as
        // long as the shaders that use them.
        std::vector<std::vector<std::unique_ptr<const MaterialShader>>> objectShaders;
        // By the model's objects: the waves of those whose bumps they are; and those of all water, by what raises them
        std::vector<std::optional<CompiledWater>> waters;
        std::vector<CompiledSea> seas;

        // The noise generators by kind and seed, which the noise shaders share and keep: one goes with the last
        // shader that samples it (a seed dragged in the explorer doesn't pile them up, 35 KB each for Perlin's)
        std::map<std::pair<NoiseKind, int>, std::weak_ptr<const raytracer::NoiseGenerator>> noiseGenerators;

        // The spectra the materials, the ambient light and the background hold (a colour's table, as a reflectance or
        // as light, a lamp, a narrow band, a measured emission: the colour they come from, Color::ofSpectrum for a
        // table) with their index in the scene's colour spectra (SceneShader::addColorSpectrum) and how many hold it:
        // a spectrum compiles once, however many channels take it, and one that nothing holds any more frees its index
        // for the next new one (an edit in place replaces a table: a curve dragged in the explorer doesn't pile them
        // up). Cleared with the scene
        struct CompiledSpectrum
        {
            Color source;
            bool light{};
            UInt_32 index{};
            ASizeT holders{};
        };

        std::vector<CompiledSpectrum> spectra;
        // The indices of the scene's colour spectra that no table holds, taken before new ones are added
        std::vector<UInt_32> freeSpectra;
        // the pairs of a reflected and a transmitted colour that send on more than all the light, warned of once per
        // rebuild (a wood's trees share their leaves' material)
        std::vector<std::pair<Color, Color>> brightTwoSided;
        // By the model's objects: the indices their materials' channels hold, one per channel
        std::vector<std::vector<UInt_32>> objectSpectra;
        // The index the ambient light's and the background's measured colours hold, none for others
        std::vector<UInt_32> ambientSpectra;
        std::vector<UInt_32> backgroundSpectra;

        // The background's stars, kept while their seed and galaxy stay, and the noise of its moons' and planets'
        // surfaces, by their seeds
        std::shared_ptr<const raytracer::sky::StarField> starField;
        std::map<UInt_32, std::shared_ptr<const raytracer::WispNoise>> surfaceNoises;
        // The background's layers of clouds
        std::vector<std::shared_ptr<const raytracer::sky::CloudLayer>> cloudLayers;
        // The mean radiance of a sky without air, its suns' light with it (linear sRGB)
        Float4 lightOfSpace{Zero<Float4>()};

        // The indices the fogs' measured colours hold
        std::vector<UInt_32> fogSpectra;

        // The fogs' forms
        std::vector<CompiledFogForm> fogForms;

        // The objects' landscapes, and the generated meshes that the lights' forms and the CSG forms' operands borrow
        // until the next rebuild (kept as they are looked up)
        std::vector<CompiledLandscape> landscapes;
        mutable std::vector<std::shared_ptr<const raytracer::Mesh>> borrowedMeshes;

        // The objects' trees, and the plants on their landscapes, whose objects are the last of the raytracer's scene
        std::vector<CompiledTree> trees;
        std::vector<CompiledPlants> plants;

        // By the model's objects: the light that a scene's fog takes from those that glow (raytracer::objectGlows);
        // empty without fog
        std::vector<raytracer::SceneShader::GlowList> objectGlows;

        // The fogs' bounds as they were compiled, which publishInfos hands on
        std::vector<CompiledObjectInfo> fogBounds;

        // How a channel takes a colour picked as a measured spectrum: not at all (as its colour under D65), as a
        // reflectance (the diffusion, reflectance, specular and translucency channels) or as light (the emittance: D65
        // through it)
        enum class SpectrumUse
        {
            None,
            Reflectance,
            Light,
        };

        std::shared_ptr<const SceneModel> applied;

        mutable std::mutex infosMutex;
        std::vector<CompiledObjectInfo> infos;
        std::vector<CompiledObjectInfo> emitterInfos;
        std::vector<CompiledObjectInfo> volumeInfos;
        Float environmentBrightness{};
        Float starBrightness{};
        Float cloudPassage{One<Float>()};
        Float ambientBrightness{};

        void rebuild(const SceneModel& model);

        // Brings the scene to a model of the structure of the one applied last, and tells the objects it changed; false
        // where a light's edit turned out to need a rebuild
        [[nodiscard]] bool updateInPlace(const SceneModel& model, std::vector<ASizeT>& changedOut);

        // Whether the object or one of its operands' materials scatters below its surface
        [[nodiscard]] bool scatters(ASizeT index) const noexcept;

        // What updateLight did to the light's emitter: at most its shaders, its placement or size too, or nothing it
        // can keep (a form light that glows now and didn't before, or the other way around)
        enum class LightUpdate
        {
            Shaded,
            Moved,
            NeedsRebuild,
        };

        // Updates the light in place
        [[nodiscard]] LightUpdate updateLight(ASizeT index, const LightModel& previous, const LightModel& light);

        // The object of its form, placed: setMaterial and setTextureTransform shade it. A landscape after the objects
        // that its clearings lie around
        [[nodiscard]] std::unique_ptr<raytracer::SceneObject> createObject(const SceneModel& wholeModel, ASizeT index);

        // What the landscape of the model's object of that index is generated from, its clearings around other objects
        // where those stand now. warn: with a warning in the log for each name without an object
        [[nodiscard]] raytracer::LandscapeParameters
        landscapeParameters(const SceneModel& model, ASizeT index, bool warn) const;

        // The solids that are cut out of it, those around other objects where these stand now
        [[nodiscard]] std::vector<FormOperandModel>
        landscapeCuts(const SceneModel& model, ASizeT index, bool warn) const;

        // What the objects of that name take of the landscape of the model's object of that index where they stand
        // now, those that stand on its ground too if grounded. use: what for, for the warning (warn) where there is
        // none
        [[nodiscard]] ObjectsFootprint footprintOf(
            const SceneModel& model, ASizeT index, const std::string& name, bool grounded, bool warn, const char* use
        ) const;

        // The landscape's mesh without its cuts; null where it has none, and, with an error in the log, where they
        // don't compile
        [[nodiscard]] std::unique_ptr<const raytracer::CutMesh> cutOut(
            const ObjectModel& object, const std::vector<FormOperandModel>& cuts, const raytracer::Mesh& ground
        ) const;

        // Generates the landscapes anew that differ now, by their own parameters or as an object in one of their
        // clearings moved, settles those whose ground, trees, plants or storm differ, and adds what they changed to
        // updateInPlace's lists; whether one of them scatters. replantedOut: whether the plants lost their objects on
        // it (removePlants)
        [[nodiscard]] bool updateLandscapes(
            const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<raytracer::SceneObject*>& movedOut,
            bool& replantedOut
        );

        // Gives a landscape's object the ground, without the landscape's cuts
        void showGround(const SceneModel& model, CompiledLandscape& landscape, raytracer::Landscape&& ground);

        // What happened on a landscape whose object has the ground without pits: fells the trees of their own on it
        // that a storm does (CompiledLandscape::trees), places its plants and fells theirs, digs the pits of those that
        // it tore out into the ground, and puts the plants onto that. The trees' objects follow with showTrees, the
        // plants' with plantObjects
        void settleLandscape(const SceneModel& model, CompiledLandscape& landscape);

        // The trees of their own that stand on the landscape's ground; and the way from the space of the model's object
        // of that index, which stands on it, into the landscape's
        [[nodiscard]] LandscapeTrees treesOn(const SceneModel& model, const CompiledLandscape& landscape) const;
        [[nodiscard]] MFloat4x4 toLandscape(const SceneModel& model, ASizeT index, ASizeT landscape) const;

        // How the tree of the model's object of that index fell on a landscape; null for one that didn't
        [[nodiscard]] const FelledTree* felledTree(ASizeT index) const noexcept;

        // Finds out what the trees that differ now are grown from
        void updateTrees(const SceneModel& model);

        // Grows the trees whose own condition or fall on a landscape differs from what the scene shows, lets moss grow
        // on them, and adds them to updateInPlace's lists; whether one of them scatters
        [[nodiscard]] bool showTrees(
            const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<raytracer::SceneObject*>& movedOut
        );

        // The highest landscape's ground in the scene under or above a point of it, by the index of its object and its
        // height, none where there is none; and the height of the ground under the model's object of that index, 0 for
        // one that doesn't stand on it (Anchor::Ground): a tree that tore a pit lies on the ground as it was
        [[nodiscard]] std::optional<std::pair<ASizeT, Float>> groundBelow(Float x, Float z) const noexcept;
        [[nodiscard]] Float groundUnder(const SceneModel& model, ASizeT index) const noexcept;

        // Puts the objects that stand on the ground where it is now, and adds those that it moved to updateInPlace's
        // lists
        void placeOnGround(
            const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<raytracer::SceneObject*>& movedOut
        );

        // Finds the places of the plants on the object's landscape, with their forms; none for an object without
        [[nodiscard]] std::optional<CompiledPlants>
        placedPlants(const ObjectModel& object, const CompiledLandscape& landscape) const;

        // Gives each tree that died or went through a storm the form of its state (damagePlants), one for all trees of
        // the same variant and state
        void damageForms(
            const std::vector<PlantsModel>& models, const std::vector<PlantFate>& fates, CompiledPlants& planted
        ) const;

        // Adds the plants' objects to the scene, after all others; and takes them all away again
        void plantObjects(const SceneModel& model, CompiledPlants& planted);
        void removePlants();

        // Gives the plants of a kind their material
        void shadePlants(const PlantsModel& model, CompiledPlants& planted, ASizeT kind);

        // The trees of the plants' variants, added to those given
        static void addTrees(const std::vector<PlantsModel>& models, std::vector<raytracer::TreeParameters>& treesOut);

        // Brings the plants to the model where their landscapes are as they were, and adds what moved to
        // updateInPlace's list
        void updatePlants(const SceneModel& model, std::vector<raytracer::SceneObject*>& movedOut);

        // The form as something that others borrow, with the meshes it borrows itself; null where it doesn't compile or
        // its file is missing
        [[nodiscard]] std::shared_ptr<const raytracer::Form> sharedForm(const FormModel& model) const;

        // The resources' mesh of the form (isMesh): a generated one's among the holder's, which keeps it
        [[nodiscard]] const raytracer::Mesh*
        meshOf(const FormModel& form, std::vector<std::shared_ptr<const raytracer::Mesh>>& holder) const;

        // Compiles a material, the numbered ones and a temperature into the object's shaders: what they sample without
        // owning it goes to inner, the indices of the colour spectra that they take to held
        void shade(
            raytracer::SceneObject& target, const MaterialModel& material, const std::vector<MaterialModel>& numbered,
            const TemperatureModel& temperature, std::vector<std::unique_ptr<const MaterialShader>>& inner,
            std::vector<UInt_32>& held
        );

        // Compiles the object's material and its numbered materials into the shaders of the model's object of that
        // index
        void setMaterial(ASizeT index, const ObjectModel& object);

        // The materials the hits of the model's object of that index name from 1
        // (raytracer::FacetIntersection::material): its CSG form's operand materials (operandMaterials), or its mesh's
        // materials (meshMaterials: its file's, those of a tree's parts or of a landscape's pits, but those the object
        // replaces) with the moss on a dead tree's, and those of a landscape's cuts after them; and its own material
        // with the moss
        [[nodiscard]] std::vector<MaterialModel> numberedMaterials(ASizeT index, const ObjectModel& object) const;
        [[nodiscard]] MaterialModel ownMaterial(ASizeT index, const ObjectModel& object) const;

        // The waves and the foam under the conditions, shared with the other water that has them
        [[nodiscard]] std::shared_ptr<const raytracer::WaterWaves> wavesOf(const raytracer::WaveConditions& conditions);
        [[nodiscard]] std::shared_ptr<const raytracer::WaterFoam> foamOf(const raytracer::WaveConditions& conditions);

        // What raises the waves of the model's object of that index, whose bump channel they are: the wind has blown
        // over as much of its water as there is, unless the model says how far
        [[nodiscard]] raytracer::WaveConditions wavesOn(ASizeT index, const WavesModel& waves) const;

        // Gives water whose form has a level top its waves as a surface (raytracer::WavyForm), and takes them where it
        // has none any more, and compiles materials anew whose waves are others where the object stands now. After all
        // objects are placed
        void raiseWaves(
            const SceneModel& model, std::vector<ASizeT>& changedOut, std::vector<raytracer::SceneObject*>& movedOut
        );
        [[nodiscard]] static std::vector<MaterialModel>
        numberedMaterials(const raytracer::Mesh& mesh, const std::vector<MeshMaterialModel>& replacements);

        // The material's channels; the shaders they sample without owning them go to inner
        [[nodiscard]] raytracer::ObjectShader::Material
        compileMaterial(const MaterialModel& material, std::vector<std::unique_ptr<const MaterialShader>>& inner);

        static void
        setTextureTransform(raytracer::SceneObject& object, const TextureTransformModel& transform) noexcept;

        // Gives the objects that scatter below their surface (a subsurface channel) their scattering groups: objects
        // of equal materials whose bounds touch or overlap share one medium, as do those they touch in turn; a group
        // lists two objects or more, an object alone has none. After the objects are placed and shaded
        void updateScatteringGroups(const SceneModel& model) const;

        [[nodiscard]] std::unique_ptr<raytracer::SceneObject> createEmitter(
            const LightModel& light, const raytracer::LightInfo& info, const std::optional<GlowingForm>& glowing
        ) const;

        // compileLight with what comes from the resources: a spot's gobo, a photometric light's profile, a form light's
        // mesh, a box, disc or tube light's images. A light compiled before gives what it shares with this one: a form
        // light its shape where that is the same (it is moved from), any light its surface (the images' brightness as
        // tables) where only the brightness, the colour and the like differ
        [[nodiscard]] raytracer::LightInfo compiledLight(
            const LightModel& light, const LightModel* previous = nullptr, raytracer::LightInfo* previousInfo = nullptr
        ) const;

        // The mesh of a form light's form, or none: for its other forms and lights, and where the file isn't there
        [[nodiscard]] const raytracer::Mesh* lightMesh(const LightModel& light) const;

        // The resources' meshes for the CSG forms' operands, the landscapes among them kept until the next rebuild
        [[nodiscard]] MeshLookup meshLookup() const;

        // The form that glows for a form light whose CSG form is no light's shape (the compiled light has none), with
        // a warning in the log, also where there is none
        [[nodiscard]] std::optional<GlowingForm>
        glowingFormOf(const LightModel& light, const raytracer::LightInfo& info) const;

        // Gives a form light's emitter object its form, the light's, and makes it the light's emitter; a mesh of too
        // many faces for a light's shape and a glowing form keep glowing only
        void setEmitterForm(
            raytracer::SceneObject& emitter, const LightModel& light, const raytracer::LightInfo& info,
            const std::optional<GlowingForm>& glowing
        ) const;

        // The emitter object's shaders: the light's radiance, a form light's by the area its compiled light or its
        // glowing form already has
        void setEmitterMaterial(
            raytracer::SceneObject& emitter, const LightModel& light, const raytracer::LightInfo& info,
            const std::optional<GlowingForm>& glowing
        ) const;

        // The background's shader; an environment of the same image in the same projection as the scene's keeps its
        // sampler (turning or brightening it builds no new grid). An ambient light that follows the background is set
        // after it
        void setBackground(const BackgroundModel& background);

        // The clouds of a sky with air as the raytracer generates them: layers and noises are kept while what they are
        // made of stays
        [[nodiscard]] std::vector<std::shared_ptr<const raytracer::sky::CloudLayer>>
        cloudLayersOf(const BackgroundModel& background);

        // The stars of a sky as they stand at its place and time, times both their brightnesses; none for others
        [[nodiscard]] std::optional<raytracer::sky::PlacedStars> placedStars(const BackgroundModel& background);

        // A sky's suns, moons and planets (compileSky), with the noises kept that they use
        [[nodiscard]] CompiledSky compiledSky(const BackgroundModel& background);
        // The noise of a seed, the one kept or a new one
        [[nodiscard]] std::shared_ptr<const raytracer::WispNoise> surfaceNoise(UInt_32 seed) const;

        // The background of a sky without air, and its suns and moons as lights (skyLightInfos); how bright they and it
        // light a white surface facing up
        [[nodiscard]] Float
        setSpace(const BackgroundModel& background, const std::optional<raytracer::sky::PlacedStars>& stars);

        // The ambient light's radiance, and a measured colour's light (D65 through it) or a lamp's, a narrow band's or a
        // measured emission's spectrum as one of the scene's colour spectra, which the raytracer takes in place of its
        // colour (SceneShader::setAmbientLight)
        void setAmbientLight(const AmbientLightModel& ambient, const BackgroundModel& background);
        // The scene's fogs (SceneShader::setFog): their colours as reflectances, measured ones as colour spectra
        void setFogs(const std::vector<FogModel>& fogs);
        // The air, the sky, the wind and the light's power (SceneShader::setHeatSurroundings), which the background has
        // a say in: a physical sky's course over the last day too (raytracer::SkyCourse)
        void setHeat(const HeatModel& heat, const BackgroundModel& background);

        // The warm air above what is warmer than the air (raytracer::HeatPlumes, in the scene's heat surroundings):
        // the objects that are held at a temperature and the lights' glowing objects, by what their surfaces give to
        // the air, and the point lights, which have no surface, by all that isn't light. In still air; after the
        // objects and lights are placed and the heat is set
        void setPlumes(const SceneModel& model);

        // A temperature with its pattern's shaders
        [[nodiscard]] raytracer::ObjectTemperature
        compileTemperature(const TemperatureModel& model, std::vector<std::unique_ptr<const MaterialShader>>& inner);

        // The lumens that a lamp's glowing object doesn't send, as heat (lampPower): over its whole surface
        [[nodiscard]] Float emitterPower(
            const LightModel& light, const raytracer::LightInfo& info, const std::optional<GlowingForm>& glowing
        ) const;
        // The glowing objects' light for the fog (SceneShader::setGlows): of all of them where there is a fog now and
        // was none before, else of those that changed (their indices)
        void updateGlows(std::span<const ASizeT> changed);
        // A fog's form, the resources' for a mesh; none where it isn't a solid (a mesh that isn't closed or is missing, a
        // disc)
        [[nodiscard]] std::shared_ptr<const raytracer::Form> fogForm(const FogModel& fog) const;
        // The fog's volume with its form, and its depths where the edge is soft: from the fogs before if one of them
        // has the same (a fog that is dragged keeps its own)
        void setFogForm(const FogModel& fog, raytracer::FogVolume& volume);

        // The channel's shader; the shaders it samples without owning them go to inner. Where the use takes a measured
        // spectrum, the channel's (a constant's, or a product's constant factors' together) goes to spectrum: alone,
        // the shader gives its colour; with other factors, they multiply it (ObjectShader::ChannelSpectrum)
        [[nodiscard]] std::unique_ptr<const MaterialShader> compileChannel(
            const ChannelModel& channel, std::vector<std::unique_ptr<const MaterialShader>>& inner,
            SpectrumUse use = SpectrumUse::None, raytracer::ObjectShader::ChannelSpectrum* spectrum = nullptr
        );

        // The index of the table's spectrum in the scene's colour spectra, as a reflectance or as light
        // (spectrum_compilation.h), compiled where it is new (in a free index where there is one)
        [[nodiscard]] UInt_32 colorSpectrumIndex(const SpectrumTable& table, bool light);

        // The same for a colour's spectrum: a measured spectrum's table (as above), or as light a lamp's, a narrow
        // band's or a measured emission's spectrum at luminance 1 (emittedSpectrum's colours)
        [[nodiscard]] UInt_32 colorSpectrumIndex(const Color& source, bool light);

        // Gives the material's channels their colours beyond the visible: a measured metal's own reflectance there, and
        // the material's (MaterialModel::beyondVisible) in its place
        void compileBeyondVisible(const MaterialModel& material, raytracer::ObjectShader::Material& compiled);

        // The object's materials (setMaterial), the ambient light or the background hold the indices of the spectra
        // they took, and let go of those they held before (holder): a spectrum that nothing holds any more frees its
        // index
        void holdSpectra(std::vector<UInt_32>& holder, std::vector<UInt_32> held);

        [[nodiscard]] std::shared_ptr<const raytracer::NoiseGenerator> noiseGenerator(NoiseKind kind, int seed);

        // What the scene knows of the model's object of that index
        [[nodiscard]] CompiledObjectInfo compiledInfo(ASizeT index) const;

        // What the scene knows of the objects for the UI: of all of them, or of those that changed, and of all lights
        void publishInfos();
        void publishInfos(std::span<const ASizeT> changed);
        void publishLightInfos();
    };
}
