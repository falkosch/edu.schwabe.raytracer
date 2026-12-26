#pragma once

#include "raytracing/shading/SceneShader.h"

namespace raytracer
{
    class SceneObject;

    // The light of a glowing object that is no light's, as form lights of its form and its radiance: what the fog
    // takes its halo from (SceneShader::setGlows). A varying emittance (a texture's) counts by its mean over what shows
    // of the object from all around. One light, two for a disc (it glows from both sides); none for an object that
    // doesn't glow, for a light's emitter, for one whose form names materials of its own (which part glows isn't
    // known) and for forms that are no light's shape (a plane).
    // spectra: the scene's colour spectra. previous: the object's glows before it changed, whose form lights are kept
    // where its form, size and turn are the same (they cost 0.2 ms to build, a mesh's more). The object must outlive
    // the glows, which refer to its form.
    [[nodiscard]] SceneShader::GlowList objectGlows(
        const SceneObject& object, const SceneShader::ColorSpectra& spectra, const SceneShader::GlowList& previous = {}
    );
}
