#pragma once

#include "Color.h"
#include "FormModel.h"

#include <raytracing/shading/fog/FogShape.h>

#include <string>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A fog of the scene: air that dims what lies behind it and in which the lights' beams and halos show (mist over
    // the ground, steam, smoke). It has no surface. Fogs that overlap add up.
    struct FogModel
    {
        std::string name;

        // How dense it is: the way over which the light falls to 1/e (37 %) in it, as a dielectric's absorption
        // distance. The shorter, the denser
        Float distance{static_cast<Float>(10)};

        // The share of the light it takes that it scatters, as a surface's colour: white mist, dark smoke
        Color color{};

        // How large its droplets are, in micrometres across: what a thermal camera sees through it goes by them
        // (dropletHeatShare). Haze and smoke 1, thin fog 10, dense fog and steam 20 and more
        Float dropletSize{static_cast<Float>(10)};

        // Where it scatters the light to (Henyey and Greenstein's mean cosine, above -1 and below 1): 0 evenly, above
        // it forwards (mist: bright halos around the lights, beams that shine towards the viewer), below it back
        Float anisotropy{};

        // Where it is: everywhere, or in a box, an ellipsoid or a form with its middle and the angles in degrees about
        // x, y and z (as an object's rotation). It is never inside objects: everywhere is what they leave free
        raytracer::FogShape shape{raytracer::FogShape::Everywhere};
        Float3 position{};
        Float3 rotation{};

        // A box or an ellipsoid: its whole sizes, and how far it thins out towards its bounds, a share of the way to
        // the middle (0: a hard edge, 1: from the middle on)
        Float3 size{Two<Float>()};
        Float softness{};

        // A form: any solid one of an object (CSG forms and layers, closed meshes, the half-space behind a plane; not a
        // disc), its operands' materials without effect, and its scale along its axes before the rotation
        FormModel form{FormModel::of(FormKind::CSG)};
        Float3 scale{One<Float>()};

        // Ground mist: from the base height upwards it thins out to 1/e over each falloff height; 0 for a fog alike at
        // every height
        Float falloffHeight{};
        Float baseHeight{};

        // Wisps: how much it varies from place to place, from 0 (even) to 1 (gaps between wisps twice as dense), the
        // size of the largest ones and their pattern
        Float wisps{};
        Float wispSize{One<Float>()};
        int wispSeed{};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const FogModel& other) const noexcept;
    };
}
