#include "raytracing/shading/sky/BodyShadow.h"
#include "../../../stdafx.h"

#include "raytracing/shading/sky/air_transmittance.h"
#include "raytracing/shading/sky/uncovered_share.h"

namespace raytracer::sky
{
    namespace
    {
        // How far the Earth's air bends light that grazes the ground (radians): twice the 35 minutes of arc by which
        // it lifts the setting sun
        constexpr auto GrazingBend = static_cast<Float>(0.02036);

        // The haze in what these rays pass: the light in the middle of the Earth's shadow is then within a magnitude of
        // what Mallama 2022 ("Lunar Eclipse Phenomena: Modeled and Explained") has, who checked it by observed eclipses
        constexpr auto Haze = static_cast<Float>(1.5);

        // The light that the air bends into the shadow, per that before it: rho, the ball's angular radius; theta, how
        // far the light's middle lies from the ball's; both seen from the shadow, as the light's angular radius.
        // A ray that passes at a height is bent by an angle that falls with the height as the air's density does, and
        // what the air takes of it does too: each angle has its height, the more light is lost the farther it is bent.
        // The light shows twice, at the near and at the far limb, squeezed to a line there: by how fast the bend
        // changes with the height, and drawn out along the limb, all around it where the three stand in line
        [[nodiscard]] Float8 bentLight(
            const Float rho, const Float theta, const Float angularRadius, const Float airHeight,
            const Float8& wavelengths
        ) noexcept
        {
            const auto least = max(Half<Float>() * angularRadius, static_cast<Float>(1e-5));
            const auto drawnOut = rho / vectorization::sqrt(theta * theta + least * least);
            const auto toHorizon = airTransmittance(Zero<Float>(), Haze, wavelengths);
            auto light = Zero<Float8>();
            for (const auto bend : {max(rho - theta, least), rho + theta})
            {
                // (what would have to be bent farther than the air at the ground does never comes)
                const auto comes =
                    clamp((GrazingBend - bend) / (Two<Float>() * least) + Half<Float>(), Zero<Float>(), One<Float>());
                if (comes > Zero<Float>())
                {
                    light += pow(toHorizon, Float8(Two<Float>() * bend / GrazingBend)) * Float8(comes / bend);
                }
            }
            return min(light * Float8(drawnOut * airHeight * rho), One<Float8>());
        }
    }

    Float8 BodyShadow::lightAt(
        const Float4& point, const Float4& direction, const Float angularRadius, const Float footprint,
        const Float8& wavelengths
    ) const noexcept
    {
        const auto towards = zeroW(center - point);
        const auto along = dot3(towards, direction);
        if (!(along > Zero<Float>()))
        {
            return One<Float8>();
        }
        const auto aside = length3(towards - direction * Float4(along));
        const auto lightRadius =
            max(along * angularRadius, max(Half<Float>() * footprint, static_cast<Float>(1e-5) * radius));
        const auto shown = uncoveredShare(lightRadius, radius, aside);
        if (!(airHeight > Zero<Float>()) || shown == One<Float>())
        {
            return Float8(shown);
        }
        return Float8(shown)
            + bentLight(radius / along, aside / along, angularRadius, airHeight, wavelengths)
            * Float8(One<Float>() - shown);
    }

    bool BodyShadow::reaches(const Float4& direction, const Float angularRadius, const Float reach) const noexcept
    {
        const auto along = dot3(center, direction);
        const auto aside = length3(zeroW(center - direction * Float4(along)));
        return along + reach > Zero<Float>() && aside - reach < radius + (along + reach) * angularRadius;
    }
}
