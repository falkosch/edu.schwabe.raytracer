#include "raytracing/shading/water/CausticNets.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/WavyForm.h"
#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/SceneShader.h"

#include <algorithm>
#include <cassert>

namespace raytracer
{
    namespace
    {
        // From so many patches and tiles on a frame starts anew: 400 and 280 MB. A preview from within a pool takes
        // up to 2700 and 1700, one from above it 200 to 700 and 100
        constexpr ASizeT MostPatches = 4096;
        constexpr ASizeT MostTiles = 16384;

        [[nodiscard]] const void* nameOf(const WavyForm& form) noexcept
        {
            return static_cast<const Intersectable<RayCast, FacetIntersection>*>(&form);
        }
    }

    std::unique_ptr<CausticNets> CausticNets::of(const SceneShader& scene, std::unique_ptr<CausticNets> previous)
    {
        if (previous && (previous->patchCount() > MostPatches || previous->tileCount() > MostTiles))
        {
            previous.reset();
        }
        std::unique_ptr<CausticNets> nets;
        const auto& lights = scene.getLights();
        const auto add = [&](const GeometryNode* const node)
        {
            // (every node of a scene's tree is a scene's object: no checked cast per object and frame, but for those
            // that may be water)
            assert(dynamic_cast<const SceneObject*>(node));
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            const auto* const object = static_cast<const SceneObject*>(node);
            const auto* const form = object->mayTransmit() && object->isFilled()
                                         ? dynamic_cast<const WavyForm*>(object->getForm())
                                         : nullptr;
            if (!form)
            {
                return;
            }
            if (!nets)
            {
                nets = std::make_unique<CausticNets>();
            }
            auto& water = nets->waters.emplace_back();
            water.form = nameOf(*form);
            const auto& waves = form->getWaves();
            const auto findPatches = [&waves](const std::vector<Water>& among)
            {
                const auto found = std::ranges::find_if(among, [&waves](const Water& other)
                {
                    return other.patches && other.patches->getWaves() == waves;
                });
                return found != among.end() ? found->patches : nullptr;
            };
            // (all water under the same wind has the same waves)
            water.patches = findPatches(nets->waters);
            if (!water.patches && previous)
            {
                water.patches = findPatches(previous->waters);
            }
            if (!water.patches)
            {
                water.patches = std::make_shared<WavePatches>(waves);
            }
            const auto eta = x(object->sampleRefractionEta(FacetIntersection{}));
            const auto findNet = [](const std::vector<Water>& among, const CausticNet& net)
            {
                for (const auto& other : among)
                {
                    for (const auto& known : other.nets)
                    {
                        if (known && known->sameAs(net))
                        {
                            return known;
                        }
                    }
                }
                return std::shared_ptr<CausticNet>();
            };
            for (const auto& light : lights)
            {
                std::shared_ptr<CausticNet> net;
                if (eta < One<Float>() && CausticNet::reaches(*light, form->getLevel(), *waves))
                {
                    net = std::make_shared<CausticNet>(water.patches, form->getLevel(), eta, *light);
                    auto known = findNet(nets->waters, *net);
                    if (!known && previous)
                    {
                        known = findNet(previous->waters, *net);
                    }
                    net = known ? std::move(known) : std::move(net);
                }
                water.nets.push_back(std::move(net));
            }
        };
        std::ranges::for_each(scene.getFiniteObjects(), add);
        std::ranges::for_each(scene.getInfiniteObjects(), add);
        if (nets)
        {
            std::ranges::sort(nets->waters, std::ranges::less(), &Water::form);
        }
        return nets;
    }

    ASizeT CausticNets::patchCount() const noexcept
    {
        auto count = Zero<ASizeT>();
        for (auto water = waters.begin(); water != waters.end(); ++water)
        {
            // (those of a wind are all its waters')
            const auto shared = std::ranges::find(waters.begin(), water, water->patches, &Water::patches) != water;
            count += shared ? Zero<ASizeT>() : water->patches->size();
        }
        return count;
    }

    ASizeT CausticNets::tileCount() const noexcept
    {
        auto count = Zero<ASizeT>();
        for (const auto& water : waters)
        {
            for (const auto& net : water.nets)
            {
                count += net ? net->size() : Zero<ASizeT>();
            }
        }
        return count;
    }

    const CausticNets::Water* CausticNets::find(const void* const form) const noexcept
    {
        const auto found = std::ranges::lower_bound(waters, form, std::ranges::less(), &Water::form);
        return found != waters.end() && found->form == form ? &*found : nullptr;
    }

    bool CausticNets::has(const void* const form) const noexcept
    {
        return find(form) != nullptr;
    }

    Float CausticNets::at(
        const void* const form, const ASizeT lightIndex, const Float4& point, const Float width
    ) const noexcept
    {
        const auto* const water = find(form);
        // (an environment's shadow rays have the index after the lights')
        return water && lightIndex < water->nets.size() && water->nets[lightIndex]
                   ? water->nets[lightIndex]->at(point, width)
                   : One<Float>();
    }
}
