#pragma once

#include "RayMedium.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct SurfaceShading;

    // The transmissive objects a ray is inside of, the innermost last: glass within glass, an ice cube in a drink, a
    // bubble of air in water. A ray in air has none (Raytrace::media is null then). The ray sees the back faces of
    // these objects, where it leaves them, and the front faces of all others (RayCast::insideIds), so it enters what
    // lies within its medium, by the two media's indices, and is in the outer one again behind it.
    // Objects that overlap without one being inside the other: the one entered last is the medium, and the surface
    // where the ray leaves the other one within it is none. No priorities (Schmidt and Budge 2002).
    class RayMedia final
    {
    public:
        // How many objects within each other a ray follows. Inside a further one it stays in the last of these: that
        // one's surfaces aren't seen from inside
        static constexpr ASizeT Capacity = 4;

        // Air
        RayMedia() noexcept;

        // The objects' ids, for RayCast::insideIds
        [[nodiscard]] const Size4* ids() const noexcept;

        [[nodiscard]] bool empty() const noexcept;

        // Whether the ray is inside the object
        [[nodiscard]] bool holds(ASizeT id) const noexcept;

        // The medium the ray is in, nullptr in air
        [[nodiscard]] const RayMedium* innermost() const noexcept;

        // Brings the surface's indices (relative to air) to what a ray in these media meets at the object's surface,
        // and tells whether it enters the object there (its front face, seen from the innermost medium) or leaves it
        // (its back face: the medium beyond is the one around it, or the same where the object isn't the innermost)
        bool meet(ASizeT id, SurfaceShading& surface) const noexcept;

        // The ray goes on inside the medium's object (unless it is inside Capacity objects already)
        void enter(const RayMedium& medium) noexcept;

        // The ray goes on outside the object
        void leave(ASizeT id) noexcept;

    private:
        void setIds() noexcept;

        Size4 idLanes;
        ASizeT count{};
        RayMedium media[Capacity];
    };
}
