#include "raytracing/shading/RayMedia.h"
#include "../../stdafx.h"

#include "raytracing/common/RefractionIndices.h"
#include "raytracing/shading/SurfaceShading.h"

namespace raytracer
{
    RayMedia::RayMedia() noexcept : idLanes(Zero<Size4>())
    {
    }

    const Size4* RayMedia::ids() const noexcept
    {
        return &idLanes;
    }

    bool RayMedia::empty() const noexcept
    {
        return count == Zero<ASizeT>();
    }

    bool RayMedia::holds(const ASizeT id) const noexcept
    {
        return anyTrue(idLanes == Size4(id));
    }

    const RayMedium* RayMedia::innermost() const noexcept
    {
        return count > Zero<ASizeT>() ? &media[count - One<ASizeT>()] : nullptr;
    }

    bool RayMedia::meet(const ASizeT id, SurfaceShading& surface) const noexcept
    {
        if (!holds(id))
        {
            if (const auto* const around = innermost())
            {
                around->surround(surface);
            }
            return true;
        }
        if (media[count - One<ASizeT>()].id != id)
        {
            // the ray stays in the medium it is in: no interface
            const auto index = y(surface.refractionEta);
            surface.refractionEta = RefractionIndices::refractionEta(index, index);
            surface.refractionIndices = One<spectral::SpectralVector>();
            surface.dispersive = false;
        }
        else if (count > One<ASizeT>())
        {
            media[count - Two<ASizeT>()].surround(surface);
        }
        return false;
    }

    void RayMedia::enter(const RayMedium& medium) noexcept
    {
        if (count < Capacity)
        {
            media[count] = medium;
            ++count;
            setIds();
        }
    }

    void RayMedia::leave(const ASizeT id) noexcept
    {
        auto kept = Zero<ASizeT>();
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            if (media[index].id != id)
            {
                media[kept] = media[index];
                ++kept;
            }
        }
        for (auto index = kept; index < count; ++index)
        {
            media[index].id = Zero<ASizeT>();
        }
        count = kept;
        setIds();
    }

    void RayMedia::setIds() noexcept
    {
        idLanes = Size4(media[0].id, media[1].id, media[2].id, media[3].id);
    }
}
