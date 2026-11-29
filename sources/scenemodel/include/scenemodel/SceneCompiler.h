#pragma once

#include "CompiledObjectInfo.h"
#include "NoiseKind.h"
#include "SceneModel.h"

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
    // the glowing objects of the sphere and box lights first (in the lights' order), then the model's objects.
    class SceneCompiler
    {
    public:
        SceneCompiler(raytracer::Scene& scene, raytracer::Resources& resources);

        ~SceneCompiler();

        SceneCompiler(const SceneCompiler&) = delete;
        SceneCompiler& operator=(const SceneCompiler&) = delete;

        // Brings the raytracer's scene to the model. Where the model's structure differs from the one applied last
        // (other objects, names, forms, materials, texture transforms, light types), it rebuilds the scene; otherwise
        // it changes the lights, the objects' placements, the ambient light and the background in place, and rebuilds
        // the scene graph only where something moved. Call it where nothing renders the scene: in work enqueued with
        // Raytracer::enqueueWork, or before rendering starts. Missing mesh files leave their objects out, missing
        // textures sample grey; both are logged.
        void apply(const SceneModel& model);

        // What the scene knows of the model's objects as applied last, by index; safe to call from any thread
        std::vector<CompiledObjectInfo> objectInfos() const;

    private:
        using MaterialShader = raytracer::ObjectShader::MaterialShader;

        raytracer::Scene* scene;
        raytracer::Resources* resources;

        std::optional<SceneModel> applied;

        // By the model's objects (nullptr where an object wasn't compiled) and lights (emitters: nullptr for point and
        // directional lights)
        std::vector<raytracer::SceneObject*> objects;
        std::vector<raytracer::LightInfo*> lights;
        std::vector<raytracer::SceneObject*> emitters;

        // Shaders that other shaders sample without owning them (products), and the noise generators of noise shaders:
        // they live as long as the objects that use them
        std::vector<std::unique_ptr<const MaterialShader>> innerShaders;
        std::map<std::pair<NoiseKind, int>, std::unique_ptr<const raytracer::NoiseGenerator>> noiseGenerators;

        mutable std::mutex infosMutex;
        std::vector<CompiledObjectInfo> infos;

        void rebuild(const SceneModel& model);

        // Updates the light in place; true where its emitter moved or changed its size
        bool updateLight(ASizeT index, const LightModel& previous, const LightModel& light);

        std::unique_ptr<raytracer::SceneObject> createObject(const ObjectModel& model);

        std::unique_ptr<raytracer::SceneObject> createEmitter(const LightModel& light, raytracer::LightInfo& info);

        void setEmitterMaterial(raytracer::SceneObject& emitter, const LightModel& light) const;

        void setBackground(const BackgroundModel& background);

        std::unique_ptr<const MaterialShader> compileChannel(const ChannelModel& channel);

        const raytracer::NoiseGenerator& noiseGenerator(NoiseKind kind, int seed);

        void publishInfos();
    };
}
