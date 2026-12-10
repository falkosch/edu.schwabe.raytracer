#pragma once

#include "CompiledObjectInfo.h"
#include "GlowingForm.h"
#include "NoiseKind.h"
#include "SceneModel.h"
#include "form_compilation.h"

#include <raytracing/common/noise/NoiseGenerator.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/Scene.h>

#include <map>
#include <memory>
#include <mutex>
#include <optional>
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

        // What the scene knows of the model's objects as applied last, by index; safe to call from any thread
        [[nodiscard]] std::vector<CompiledObjectInfo> objectInfos() const;

        // The same of one object (not compiled where the index is out of range); safe to call from any thread
        [[nodiscard]] CompiledObjectInfo objectInfo(ASizeT index) const;

        // What the scene knows of the glowing objects of the model's lights as applied last, by the lights' index (not
        // compiled for point and directional lights, which have none), and of their gobos; safe to call from any thread
        [[nodiscard]] std::vector<CompiledObjectInfo> lightInfos() const;

        [[nodiscard]] CompiledObjectInfo lightInfo(ASizeT index) const;

        // How bright the environment background as applied last lights a white surface facing up (+y), without shadows:
        // the luminance of its irradiance over pi, in the units of the lights' brightness; 0 without an environment.
        // Safe to call from any thread
        [[nodiscard]] Float environmentLight() const;

    private:
        using MaterialShader = raytracer::ObjectShader::MaterialShader;

        raytracer::Scene* scene;
        raytracer::Resources* resources;

        // By the model's objects (nullptr where an object wasn't compiled) and lights (emitters: nullptr for point and
        // directional lights)
        std::vector<raytracer::SceneObject*> objects;
        std::vector<raytracer::LightInfo*> lights;
        std::vector<raytracer::SceneObject*> emitters;
        // per light: the form of its glowing object where the light has none (a GlowingForm's), which the object
        // borrows
        std::vector<std::shared_ptr<const raytracer::Form>> glowForms;
        // A sky's sun, the scene's last light (nullptr without a sky)
        raytracer::LightInfo* sun{};

        // By the model's objects: the shaders that their shaders sample without owning them (products); and the noise
        // generators of noise shaders. They live as long as the shaders that use them.
        std::vector<std::vector<std::unique_ptr<const MaterialShader>>> objectShaders;
        std::map<std::pair<NoiseKind, int>, std::unique_ptr<const raytracer::NoiseGenerator>> noiseGenerators;

        std::optional<SceneModel> applied;

        mutable std::mutex infosMutex;
        std::vector<CompiledObjectInfo> infos;
        std::vector<CompiledObjectInfo> emitterInfos;
        Float environmentBrightness{};

        void rebuild(const SceneModel& model);

        // Updates the light in place; true where its emitter moved or changed its size
        [[nodiscard]] bool updateLight(ASizeT index, const LightModel& previous, const LightModel& light);

        // The object of its form, placed: setMaterial and setTextureTransform shade it
        [[nodiscard]] std::unique_ptr<raytracer::SceneObject> createObject(const ObjectModel& model) const;

        // Compiles the object's material and its CSG form's operand materials into the shaders of the model's object of
        // that index
        void setMaterial(ASizeT index, const ObjectModel& object);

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
        // mesh
        [[nodiscard]] raytracer::LightInfo compiledLight(const LightModel& light) const;

        // The mesh of a form light's form, or none: for its other forms and lights, and where the file isn't there
        [[nodiscard]] const raytracer::Mesh* lightMesh(const LightModel& light) const;

        // The resources' meshes by their names, for the CSG forms' operands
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
        // sampler (turning or brightening it builds no new grid)
        void setBackground(const BackgroundModel& background);

        // The channel's shader; the shaders it samples without owning them go to inner
        [[nodiscard]] std::unique_ptr<const MaterialShader> compileChannel(
            const ChannelModel& channel, std::vector<std::unique_ptr<const MaterialShader>>& inner
        );

        [[nodiscard]] const raytracer::NoiseGenerator& noiseGenerator(NoiseKind kind, int seed);

        void publishInfos();
    };
}
