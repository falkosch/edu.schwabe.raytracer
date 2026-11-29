#include "scenemodel/SceneCompiler.h"
#include "../stdafx.h"

#include "scenemodel/color_conversion.h"
#include "scenemodel/light_compilation.h"
#include "scenemodel/pass_index.h"

#include <raytracing/common/noise/PerlinNoiseGenerator.h>
#include <raytracing/common/noise/SimplexNoiseGenerator.h>
#include <raytracing/shading/shaders/ConcatenatingShader.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>
#include <raytracing/shading/shaders/NoiseGeneratorMap.h>

#include <logging.h>

#include <functional>
#include <string>

static const auto Log = logging::scope("Scene");

namespace scenemodel
{
    using namespace raytracer;

    namespace
    {
        using MaterialShader = ObjectShader::MaterialShader;
        using MultiplyingMaterialShader = ConcatenatingShader<
            ObjectShader, FacetIntersection, Float4, std::multiplies<Float4>, MaterialShader, MaterialShader>;

        // The housing of a box light where its faces don't glow: a light grey matte
        const Float4 HousingDiffusion{0.6f, 0.6f, 0.6f, 0.f};

        Float3 toFloat3(const Vector3& values)
        {
            return Float3(values[0], values[1], values[2]);
        }

        Float4 constantValue(const Color& color)
        {
            const auto rgb = toLinearSRGB(color);
            return Float4(rgb[0], rgb[1], rgb[2], Zero<Float>());
        }

        Vector3 toVector3(const Float4& values)
        {
            return {x(values), y(values), z(values)};
        }

        std::string objectId(const ObjectModel& model, const ASizeT index)
        {
            return model.name.empty() ? "object " + std::to_string(index) : model.name;
        }

        std::string lightId(const LightModel& light, const ASizeT index)
        {
            return light.name.empty() ? "light " + std::to_string(index) : light.name;
        }

        bool hasEmitter(const LightModel& light)
        {
            return light.type == LightType::Sphere || light.type == LightType::Box;
        }

        // Whether the objects differ in more than what changes in place: placement, material, texture transform, notes
        bool sameObjectStructure(const ObjectModel& a, const ObjectModel& b)
        {
            return a.name == b.name && a.form == b.form;
        }

        bool sameStructure(const SceneModel& a, const SceneModel& b)
        {
            if (a.objects.size() != b.objects.size() || a.lights.size() != b.lights.size())
            {
                return false;
            }
            for (auto index = Zero<ASizeT>(); index < a.objects.size(); ++index)
            {
                if (!sameObjectStructure(a.objects[index], b.objects[index]))
                {
                    return false;
                }
            }
            for (auto index = Zero<ASizeT>(); index < a.lights.size(); ++index)
            {
                if (a.lights[index].type != b.lights[index].type || a.lights[index].name != b.lights[index].name)
                {
                    return false;
                }
            }
            return true;
        }

        // The placement of a light's glowing object: a sphere of its radius or a box of its size and rotation
        bool sameEmitterPlacement(const LightModel& a, const LightModel& b)
        {
            return a.position == b.position && a.radius == b.radius && a.size == b.size && a.rotation == b.rotation;
        }

        // The thinnest a glowing object gets (half its size): a rectangle light (a zero size) glows from a thin box, as
        // an object of no thickness has no inverse model matrix
        constexpr Float MinEmitterExtent = 1e-4f;

        void placeEmitter(SceneObject& emitter, const LightModel& light)
        {
            emitter.resetModelMatrix();
            if (light.type == LightType::Sphere)
            {
                const auto radius = std::max(light.radius, MinEmitterExtent);
                emitter.scale(Float3(radius, radius, radius));
            }
            else
            {
                emitter.scale(max(toFloat3(light.size) * Float3(Half<Float>()), Float3(MinEmitterExtent)));
                emitter.rotate(toFloat3(light.rotation));
            }
            emitter.translate(toFloat3(light.position));
        }

        // Places the object as the model says: the mesh fitted to its size, scaled, rotated, translated to its anchor
        void placeObject(SceneObject& object, const ObjectModel& model)
        {
            const auto& placement = model.placement;
            auto scale = toFloat3(placement.scale);
            const auto* form = object.getForm();
            if (model.form.kind == FormKind::Mesh && model.form.fit > Zero<Float>())
            {
                scale = scale * Float3(model.form.fit / max3(extents(form->getBounding())));
            }
            auto translation = toFloat3(placement.translation);
            if (placement.anchor == Anchor::Bottom && !form->isInfinite())
            {
                // forms are centered on their origin: half their height lifts the bottom to the translation
                const auto halfHeight = Half<Float>() * y(scale) * y(extents(form->getBounding()));
                translation = Float3(x(translation), y(translation) + halfHeight, z(translation));
            }
            object.resetModelMatrix();
            object.scale(scale);
            object.rotate(toFloat3(placement.rotation));
            object.translate(translation);
        }
    }

    SceneCompiler::SceneCompiler(Scene& sceneIn, Resources& resourcesIn) : scene(&sceneIn), resources(&resourcesIn)
    {
    }

    SceneCompiler::~SceneCompiler() = default;

    void SceneCompiler::apply(const SceneModel& model)
    {
        if (!applied || !sameStructure(*applied, model))
        {
            rebuild(model);
        }
        else
        {
            auto moved = false;
            for (auto index = Zero<ASizeT>(); index < model.objects.size(); ++index)
            {
                if (!objects[index])
                {
                    continue;
                }
                const auto& object = model.objects[index];
                const auto& previous = applied->objects[index];
                if (object.placement != previous.placement)
                {
                    placeObject(*objects[index], object);
                    moved = true;
                }
                if (object.material != previous.material)
                {
                    setMaterial(index, object.material);
                }
                if (object.textureTransform != previous.textureTransform)
                {
                    setTextureTransform(*objects[index], object.textureTransform);
                }
            }
            for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
            {
                if (model.lights[index] != applied->lights[index])
                {
                    moved |= updateLight(index, applied->lights[index], model.lights[index]);
                }
            }
            if (model.ambient != applied->ambient)
            {
                scene->setAmbientLight(RGBS(ambientRadiance(model.ambient)));
            }
            if (model.background != applied->background)
            {
                setBackground(model.background);
            }
            if (moved)
            {
                scene->buildSceneGraph();
            }
        }
        applied = model;
        publishInfos();
    }

    std::vector<CompiledObjectInfo> SceneCompiler::objectInfos() const
    {
        std::lock_guard lock(infosMutex);
        return infos;
    }

    CompiledObjectInfo SceneCompiler::objectInfo(const ASizeT index) const
    {
        std::lock_guard lock(infosMutex);
        return index < infos.size() ? infos[index] : CompiledObjectInfo{};
    }

    std::vector<CompiledObjectInfo> SceneCompiler::lightInfos() const
    {
        std::lock_guard lock(infosMutex);
        return emitterInfos;
    }

    CompiledObjectInfo SceneCompiler::lightInfo(const ASizeT index) const
    {
        std::lock_guard lock(infosMutex);
        return index < emitterInfos.size() ? emitterInfos[index] : CompiledObjectInfo{};
    }

    void SceneCompiler::rebuild(const SceneModel& model)
    {
        auto& sceneObjects = scene->getSceneObjects();
        auto& sceneLights = scene->getLights();
        sceneObjects.clear();
        sceneLights.clear();
        // after the objects that sample them
        objectShaders.clear();
        objects.clear();
        lights.clear();
        emitters.clear();

        setBackground(model.background);
        scene->setAmbientLight(RGBS(ambientRadiance(model.ambient)));

        for (auto index = Zero<ASizeT>(); index < model.lights.size(); ++index)
        {
            const auto& light = model.lights[index];
            auto info = std::make_unique<LightInfo>(compileLight(light));
            SceneObject* emitter = nullptr;
            if (hasEmitter(light))
            {
                auto created = createEmitter(light, *info);
                created->setPassIndex(lightPassIndex(index));
                emitter = created.get();
                sceneObjects.push_back(std::move(created));
            }
            lights.push_back(info.get());
            emitters.push_back(emitter);
            sceneLights.push_back(std::move(info));
        }

        for (auto index = Zero<ASizeT>(); index < model.objects.size(); ++index)
        {
            const auto& object = model.objects[index];
            auto created = createObject(object);
            objectShaders.emplace_back();
            if (!created)
            {
                objects.push_back(nullptr);
                continue;
            }
            created->setPassIndex(objectPassIndex(index));
            objects.push_back(created.get());
            setMaterial(index, object.material);
            setTextureTransform(*created, object.textureTransform);
            sceneObjects.push_back(std::move(created));
        }

        scene->buildSceneGraph();
    }

    bool SceneCompiler::updateLight(const ASizeT index, const LightModel& previous, const LightModel& light)
    {
        // assigned in place: the emitter keeps pointing at the light
        *lights[index] = compileLight(light);
        auto* emitter = emitters[index];
        if (!emitter)
        {
            return false;
        }
        setEmitterMaterial(*emitter, light);
        if (sameEmitterPlacement(previous, light))
        {
            return false;
        }
        placeEmitter(*emitter, light);
        return true;
    }

    std::unique_ptr<SceneObject> SceneCompiler::createObject(const ObjectModel& model)
    {
        auto object = std::make_unique<SceneObject>(objectId(model, objects.size()));
        switch (model.form.kind)
        {
        case FormKind::Sphere:
            object->setForm(std::make_unique<Sphere>());
            break;
        case FormKind::Box:
            object->setForm(std::make_unique<Box>(model.form.boxMapping));
            break;
        case FormKind::Plane:
            object->setForm(std::make_unique<Plane>());
            break;
        case FormKind::Mesh:
            {
                const auto* mesh = resources->getMesh(model.form.mesh);
                if (!mesh || mesh->getFaceCount() == Zero<ASizeT>())
                {
                    Log.error([name = model.name, mesh = model.form.mesh]
                    {
                        return "Object '" + name + "': mesh '" + mesh + "' not found in data/meshes";
                    });
                    return nullptr;
                }
                object->setForm(mesh);
                break;
            }
        }

        placeObject(*object, model);
        return object;
    }

    void SceneCompiler::setMaterial(const ASizeT index, const MaterialModel& material)
    {
        auto& object = *objects[index];
        // the old products go as the new shaders replace them, the inner shaders they sample only after them
        std::vector<std::unique_ptr<const MaterialShader>> inner;
        object.setDiffusionShader(compileChannel(material.effectiveChannel(MaterialChannel::Diffusion), inner));
        object.setReflectanceShader(compileChannel(material.effectiveChannel(MaterialChannel::Reflectance), inner));
        object.setSpecularShader(compileChannel(material.effectiveChannel(MaterialChannel::Specular), inner));
        object.setRoughnessShader(compileChannel(material.effectiveChannel(MaterialChannel::Roughness), inner));
        object.setTransmittanceShader(compileChannel(material.effectiveChannel(MaterialChannel::Transmittance), inner));
        object.setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, material.ior)
        ));
        object.setEmittanceShader(compileChannel(material.effectiveChannel(MaterialChannel::Emittance), inner));
        objectShaders[index] = std::move(inner);
    }

    void SceneCompiler::setTextureTransform(SceneObject& object, const TextureTransformModel& transform)
    {
        object.resetTextureMatrix();
        if (transform != TextureTransformModel{})
        {
            object.scaleTexture(Float2(transform.scale[0], transform.scale[1]));
            object.rotateTexture(transform.rotation);
            object.translateTexture(Float2(transform.translation[0], transform.translation[1]));
        }
    }

    std::unique_ptr<SceneObject> SceneCompiler::createEmitter(const LightModel& light, LightInfo& info)
    {
        auto emitter = std::make_unique<SceneObject>(lightId(light, lights.size()));
        if (light.type == LightType::Sphere)
        {
            emitter->setForm(std::make_unique<Sphere>());
        }
        else
        {
            emitter->setForm(std::make_unique<Box>());
        }
        emitter->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(Float4(1.f, 1.f, 1.f, 0.f)));
        emitter->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
        emitter->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum)
        ));
        setEmitterMaterial(*emitter, light);
        placeEmitter(*emitter, light);
        emitter->setLightEmitter(&info);
        return emitter;
    }

    void SceneCompiler::setEmitterMaterial(SceneObject& emitter, const LightModel& light) const
    {
        const auto radiance = emitterRadiance(light);
        if (light.type == LightType::Box)
        {
            // the box glows from the light's emitting faces only; the others are the housing
            const auto faces = light.emittingFaces & LightModel::AllFaces;
            emitter.setEmittanceShader(
                std::make_unique<Resources::BoxFacesMaterialShader>(faces, radiance, Zero<Float4>())
            );
            emitter.setDiffusionShader(
                std::make_unique<Resources::BoxFacesMaterialShader>(faces, Zero<Float4>(), HousingDiffusion)
            );
            return;
        }
        emitter.setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(radiance));
        emitter.setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>()));
    }

    void SceneCompiler::setBackground(const BackgroundModel& background)
    {
        if (background.kind == BackgroundKind::Environment)
        {
            if (const auto* image = resources->getPPM(background.texture))
            {
                scene->setBackgroundShader(
                    std::make_unique<EnvironmentShader>(*image, background.projection, background.horizonRadius)
                );
                return;
            }
            Log.error([texture = background.texture]
            {
                return "Background: texture '" + texture + "' not found in data/textures";
            });
            scene->setBackgroundShader(std::make_unique<RGBBackgroundShader>(RGBS::black()));
            return;
        }
        scene->setBackgroundShader(std::make_unique<RGBBackgroundShader>(RGBS(constantValue(background.color))));
    }

    std::unique_ptr<const SceneCompiler::MaterialShader> SceneCompiler::compileChannel(
        const ChannelModel& channel, std::vector<std::unique_ptr<const MaterialShader>>& inner
    )
    {
        switch (channel.kind)
        {
        case ChannelKind::Constant: return std::make_unique<Resources::ConstMaterialShader>(constantValue(channel.color));

        case ChannelKind::Texture:
            {
                const auto* image = channel.linear ? resources->getLinearPPM(channel.texture)
                                                   : resources->getPPM(channel.texture);
                if (!image)
                {
                    Log.error([texture = channel.texture]
                    {
                        return "Texture '" + texture + "' not found in data/textures, sampling grey instead";
                    });
                    return std::make_unique<Resources::ConstMaterialShader>(Float4(0.5f, 0.5f, 0.5f, 0.f));
                }
                return std::make_unique<HDRImageShader>(*image, channel.wrap);
            }

        case ChannelKind::Noise:
            {
                const auto& generator = noiseGenerator(channel.noise, channel.seed);
                switch (std::clamp(channel.octaves, 1, 8))
                {
                case 1: return std::make_unique<NoiseGeneratorMap<1>>(generator);
                case 2: return std::make_unique<NoiseGeneratorMap<2>>(generator);
                case 3: return std::make_unique<NoiseGeneratorMap<3>>(generator);
                case 4: return std::make_unique<NoiseGeneratorMap<4>>(generator);
                case 5: return std::make_unique<NoiseGeneratorMap<5>>(generator);
                case 6: return std::make_unique<NoiseGeneratorMap<6>>(generator);
                case 7: return std::make_unique<NoiseGeneratorMap<7>>(generator);
                default: return std::make_unique<NoiseGeneratorMap<8>>(generator);
                }
            }

        case ChannelKind::Normals: return std::make_unique<IntersectionNormalShader>();

        case ChannelKind::Product:
            {
                // the constant factors multiply into one, the others multiply pairwise; the inner shaders live here
                auto constant = Float4(1.f, 1.f, 1.f, 0.f);
                auto hasConstant = false;
                std::unique_ptr<const MaterialShader> product;
                for (const auto& factor : channel.factors)
                {
                    if (factor.kind == ChannelKind::Constant)
                    {
                        constant = constant * constantValue(factor.color);
                        hasConstant = true;
                        continue;
                    }
                    auto shader = compileChannel(factor, inner);
                    if (!product)
                    {
                        product = std::move(shader);
                        continue;
                    }
                    inner.push_back(std::move(product));
                    inner.push_back(std::move(shader));
                    product = std::make_unique<MultiplyingMaterialShader>(
                        std::multiplies<Float4>{}, *inner[inner.size() - 2], *inner.back()
                    );
                }
                if (!product)
                {
                    return std::make_unique<Resources::ConstMaterialShader>(constant);
                }
                if (!hasConstant)
                {
                    return product;
                }
                inner.push_back(std::move(product));
                return std::make_unique<Resources::MultiplyByConstMaterialShader>(constant, *inner.back());
            }
        }
        return std::make_unique<Resources::ConstMaterialShader>(Zero<Float4>());
    }

    const NoiseGenerator& SceneCompiler::noiseGenerator(const NoiseKind kind, const int seed)
    {
        auto& generator = noiseGenerators[{kind, seed}];
        if (!generator)
        {
            if (kind == NoiseKind::Perlin)
            {
                generator = std::make_unique<PerlinNoiseGenerator>(static_cast<UInt_64>(seed));
            }
            else
            {
                generator = std::make_unique<SimplexNoiseGenerator>(static_cast<unsigned>(seed));
            }
        }
        return *generator;
    }

    void SceneCompiler::publishInfos()
    {
        const auto infosOf = [](const std::vector<SceneObject*>& compiledObjects)
        {
            std::vector<CompiledObjectInfo> compiled(compiledObjects.size());
            for (auto index = Zero<ASizeT>(); index < compiledObjects.size(); ++index)
            {
                const auto* object = compiledObjects[index];
                if (!object)
                {
                    continue;
                }
                auto& info = compiled[index];
                const auto* form = object->getForm();
                info.compiled = true;
                info.faces = form->getFaceCount();
                info.infinite = form->isInfinite();
                if (!info.infinite)
                {
                    const auto bounds =
                        static_cast<const GeometryNode&>(*object).includeInBounding(AxisAlignedBoundingBox{});
                    info.boundsMin = toVector3(bounds.minimum);
                    info.boundsMax = toVector3(bounds.maximum);
                }
                if (const auto* mesh = dynamic_cast<const Mesh*>(form))
                {
                    if (const auto* graph = mesh->getGraph())
                    {
                        info.treeNodes = graph->nodeCount();
                        info.treeDepth = graph->depth();
                    }
                }
            }
            return compiled;
        };
        auto compiled = infosOf(objects);
        auto compiledEmitters = infosOf(emitters);
        std::lock_guard lock(infosMutex);
        infos = std::move(compiled);
        emitterInfos = std::move(compiledEmitters);
    }
}
