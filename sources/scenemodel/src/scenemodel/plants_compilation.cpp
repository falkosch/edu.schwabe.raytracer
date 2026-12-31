#include "scenemodel/plants_compilation.h"
#include "../stdafx.h"

#include <raytracing/geometry/forms/meshes/Mesh.h>

#include <algorithm>
#include <limits>

namespace scenemodel
{
    std::vector<FormModel> plantForms(const PlantsModel& model)
    {
        std::vector<FormModel> forms{model.plant.form};
        // the landscape's storm counts
        forms.front().tree.condition.storm = {};
        if (model.plant.form.kind == FormKind::Tree)
        {
            const auto variants = std::clamp(model.variants, 1, PlantsModel::MaxVariants);
            const auto drought = model.plant.form.tree.condition.drought;
            forms.front().tree.condition.drought = variantDrought(drought, 0, variants);
            for (auto variant = 1; variant < variants; ++variant)
            {
                forms.push_back(forms.front());
                // (past the largest seed from the smallest on)
                auto& seed = forms.back().tree.seed;
                seed = (seed + variant) % (TreeModel::MaxSeed + 1);
                forms.back().tree.condition.drought = variantDrought(drought, variant, variants);
            }
        }
        return forms;
    }

    Float variantDrought(const Float drought, const int variant, const int variants) noexcept
    {
        const auto place = (static_cast<Float>(variant) + Half<Float>()) / static_cast<Float>(variants);
        return drought <= Half<Float>()
                   ? drought * Two<Float>() * place
                   : One<Float>() - (One<Float>() - drought) * Two<Float>() * (One<Float>() - place);
    }

    Float crownRadius(const raytracer::Form& form, const Float3& scale) noexcept
    {
        const auto level = convert<Float4>(scale) * (OneX<Float4>() + OneZ<Float4>());
        auto squared = Zero<Float4>();
        const auto reach = [&](const Float4& point)
        {
            const auto offset = point * level;
            squared = max(squared, dot3v(offset, offset));
        };
        if (const auto* const mesh = dynamic_cast<const raytracer::Mesh*>(&form))
        {
            std::ranges::for_each(mesh->getVertices(), reach);
        }
        else
        {
            const auto& bounds = form.getBounding();
            reach(max(abs(bounds.minimum), abs(bounds.maximum)));
        }
        return x(sqrt(squared));
    }

    raytracer::PlantSpread compilePlants(const PlantsModel& model, const Float crownRadius) noexcept
    {
        constexpr auto Unlimited = std::numeric_limits<Float>::infinity();
        raytracer::PlantSpread spread;
        spread.seed = static_cast<UInt_32>(model.seed);
        spread.density = max(model.density, Zero<Float>());
        spread.spacing = max(model.spacing, Zero<Float>());
        spread.leastSize = max(min(model.leastSize, model.mostSize), Zero<Float>());
        spread.mostSize = max(max(model.leastSize, model.mostSize), Zero<Float>());
        spread.lowest = model.lowest.value_or(-Unlimited);
        spread.highest = model.highest.value_or(Unlimited);
        spread.flattest = model.flattest;
        spread.steepest = model.steepest;
        spread.crownRadius = crownRadius;
        spread.variants = static_cast<UInt_32>(
            model.plant.form.kind == FormKind::Tree ? std::clamp(model.variants, 1, PlantsModel::MaxVariants) : 1
        );
        return spread;
    }

    bool samePlaces(const PlantsModel& a, const PlantsModel& b)
    {
        // all but the names and materials: a new member counts until it is left out here
        const auto placeOf = [](const PlantsModel& model)
        {
            auto place = model;
            place.name.clear();
            place.plant.material = {};
            place.plant.meshMaterials.clear();
            return place;
        };
        return placeOf(a) == placeOf(b);
    }
}
