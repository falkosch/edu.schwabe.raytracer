#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;
    class SceneObject;

    // An object that sends a lamp's light on as caustics (ObjectShader::causticStrength), as the photons are sent at
    // it: by points of the box around it, the form's bounds placed as the object is. A light's every way to the object
    // enters that box once.
    class CausticCaster
    {
    public:
        // a point of the box's surface, its outer normal there and the point's density per area; 0 for none
        struct Point
        {
            Float4 position;
            Float4 normal;
            Float density{};
        };

        // For an object with a form that has bounds
        explicit CausticCaster(const SceneObject& object) noexcept;

        // The point of the box for the variables in [0, 1), more of them on the faces that look towards the light
        [[nodiscard]] Point pointTowards(const LightInfo& light, Float xiX, Float xiY) const noexcept;

        [[nodiscard]] bool contains(const Float4& point) const noexcept;

        [[nodiscard]] const SceneObject& object() const noexcept;

        // (ObjectShader::causticStrength)
        [[nodiscard]] Float strength() const noexcept;

    private:
        const SceneObject* sceneObject;

        // the faces in lanes, two of them without area: their middles, their edges' halves, their outer normals and
        // areas
        Float3x8 middles;
        Float3x8 halfEdgesU;
        Float3x8 halfEdgesV;
        Float3x8 normals;
        Float8 areas;
    };
}
