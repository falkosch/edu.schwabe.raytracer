#pragma once

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The pass indices the compiler gives the raytracer's objects (raytracer::ObjectGeometry::setPassIndex), which a
    // render's primary rays write per pixel (raytracer::RaytraceOutput::passIndexMap), so that a pixel names the
    // model's object or light it shows: 1 plus the index of a model's object, LightPassIndexFlag with the index of a
    // light whose glowing object it is. 0 is none (the background).
    constexpr UInt_32 LightPassIndexFlag = 0x80000000u;

    [[nodiscard]] UInt_32 objectPassIndex(ASizeT objectIndex) noexcept;

    [[nodiscard]] UInt_32 lightPassIndex(ASizeT lightIndex) noexcept;

    // The index of the model's object or light that the pass index names; nullopt where it names none or the other kind
    [[nodiscard]] std::optional<ASizeT> objectOfPassIndex(UInt_32 passIndex) noexcept;

    [[nodiscard]] std::optional<ASizeT> lightOfPassIndex(UInt_32 passIndex) noexcept;
}
