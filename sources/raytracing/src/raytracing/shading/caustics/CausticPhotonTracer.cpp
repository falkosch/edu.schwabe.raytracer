#include "raytracing/shading/caustics/CausticPhotonTracer.h"
#include "../../../stdafx.h"

#include "raytracing/common/StatisticsCookie.h"
#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/DispersedIndices.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/SceneShader.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/SpotLightGeometry.h"
#include "raytracing/shading/SurfaceShading.h"
#include "raytracing/shading/beer_lambert_transmittance.h"
#include "raytracing/shading/brdf/ThinFilm.h"
#include "raytracing/shading/brdf/refracted_lobe_roughness.h"
#include "raytracing/shading/brdf/surface_fresnel.h"
#include "raytracing/shading/caustics/bends_light.h"
#include "raytracing/shading/fog/Fog.h"
#include "raytracing/shading/fog/LightFluence.h"

#include <shading/scrambled_sobol_point.h>

#include <algorithm>
#include <array>
#include <bit>
#include <limits>

namespace raytracer
{
    namespace
    {
        constexpr UInt_32 PhotonSeed = 0xcb00u;
        constexpr UInt_32 PlaceSeed = 0xcb01u;

        // The chord between the directions of a dispersed photon's first and last wavelength from which it splits:
        // about a quarter of a degree, half a centimetre a metre on
        constexpr auto SplitChord = static_cast<Float>(0.005);

        // Below this share of its flux a photon goes on by chance, as much brighter where it does
        constexpr auto DimShare = static_cast<Float>(0.1);

        // The longest way through glass and mirrors, whatever the trace depth
        constexpr ASizeT MostEvents = 32;

        [[nodiscard]] spectral::SpectralVector::VectorBoolType maskOf(const UInt_32 lanes) noexcept
        {
            auto values = Zero<spectral::SpectralVector>();
            for (auto rest = lanes; rest != Zero<UInt_32>(); rest &= rest - One<UInt_32>())
            {
                values[static_cast<ASizeT>(std::countr_zero(rest))] = One<Float>();
            }
            return values > Zero<spectral::SpectralVector>();
        }

        [[nodiscard]] Float meanOf(const spectral::SpectralVector& spectrum, const UInt_32 lanes) noexcept
        {
            const auto sum = lanes == Raytrace::AllLanes
                                 ? horizontalSum(spectrum)
                                 : horizontalSum(select(maskOf(lanes), spectrum, Zero<spectral::SpectralVector>()));
            return sum / static_cast<Float>(std::popcount(lanes));
        }

        // The most that shadingCorrection makes of a photon: those that graze a facet are as rare as they are bright
        constexpr auto MostCorrection = static_cast<Float>(8);

        // What a surface whose normals are bent (smoothed facets, a normal map) makes of a photon's flux, so that it
        // brings the light that a ray the other way finds there (Veach 1997, 5.3): the photons fall on the facet by its
        // own cosine, and leave it by the bent normal's. 1 where the two are the same
        [[nodiscard]] Float shadingCorrection(
            const Float4& arriving, const Float4& leaving, const Float4& normal, const Float4& geometricNormal
        ) noexcept
        {
            const auto cosines = vectorization::abs(Float4(
                dot3(arriving, normal), dot3(leaving, geometricNormal), dot3(arriving, geometricNormal),
                dot3(leaving, normal)
            ));
            const auto least = Epsilon<Float>();
            return min(x(cosines) * y(cosines) / max(z(cosines) * w(cosines), least), MostCorrection);
        }

        [[nodiscard]] bool isDark(const spectral::SpectralVector& flux) noexcept
        {
            // (what is no number is dark too)
            return !(spectral::spectralMax(flux) > Zero<Float>());
        }
    }

    CausticPhotonTracer::CausticPhotonTracer(
        const SceneShader& sceneIn, const std::span<const SpectralContext> contextsIn, const CausticPairs& pairsIn,
        RaytracerCache& cacheIn
    ) noexcept
        : scene(sceneIn), contexts(contextsIn), pairs(pairsIn), cache(cacheIn)
    {
    }

    void CausticPhotonTracer::send(const ASizeT index, const ASizeT pair, CausticPhotonTree::Photons& landed)
    {
        const auto& sent = pairs[pair];
        const auto& caster = pairs.casterOf(sent);
        const auto& light = *scene.getLights()[sent.light];
        // The photon's place on the caster's box (two dimensions), what the light sends there from one of its points
        // (two for them, one for the pick), and the context whose wavelengths it carries: all six of one sequence,
        // since the places and the points of two would go with each other. (By the index in turn, each of eight
        // contexts had an eighth of the caster of its own: the sequence's first coordinate goes by the index's last
        // bits, and dispersed photons, which only the pixels of like wavelengths read, lay in bands of one hue each)
        const auto xi = scrambledSobolPoint(deriveSeed(PlaceSeed, cache.configuration.seedOffset), index);
        const auto& context = contexts[min(
            static_cast<ASizeT>(xi[5] * static_cast<Float>(contexts.size())), contexts.size() - One<ASizeT>()
        )];
        const auto place = caster.pointTowards(light, xi[0], xi[1]);
        if (!(place.density > Zero<Float>()))
        {
            return;
        }
        Float8 xiX, xiY;
        sequencePoints2D(Zero<UInt4_32>(), Zero<ASizeT>(), xiX, xiY);
        xiX = fract(xiX + Float8(xi[2]));
        xiY = fract(xiY + Float8(xi[3]));
        const auto seed =
            deriveSeed(deriveSeed(PhotonSeed, cache.configuration.seedOffset), static_cast<UInt_32>(index));
        const auto fluence = LightFluence::sample(
            light, sent.traced, place.position, xiX, xiY,
            light.isForm() ? sequencePoints1D(seed, Zero<ASizeT>()) : Zero<Float8>(), xi[4]
        );
        if (!(fluence.factor > Zero<Float>()))
        {
            return;
        }

        const auto distant = light.isDirectional();
        const auto lightPoint =
            distant ? fluence.direction : oneW(place.position + fluence.direction * Float4(fluence.distance));
        // Every way from the light to the caster counts once: where it enters the box, or for a point of the light
        // within the box where it leaves it
        const auto within = !distant && caster.contains(lightPoint);
        const auto cosine = dot3(place.normal, fluence.direction) * (within ? NegativeOne<Float>() : One<Float>());
        if (!(cosine > Zero<Float>()))
        {
            return;
        }
        auto flux = spectral::SpectralVector(fluence.factor * cosine / place.density);
        if (fluence.colored)
        {
            flux *= SceneShader::colourShare(fluence.color, context);
        }
        if (fluence.bounces > Zero<ASizeT>())
        {
            const auto reflectance = context.hullReflectanceOf(*light.spot).data;
            for (auto bounce = Zero<ASizeT>(); bounce < fluence.bounces; ++bounce)
            {
                flux *= reflectance;
            }
        }
        auto start = SceneIntersection();
        start.vertex = within ? lightPoint : place.position;
        if (!within)
        {
            flux *= scene.straightLight(
                start, fluence.direction, fluence.distance, sent.light, context, cache.shadowCache, cache.statistics
            );
        }
        if (isDark(flux))
        {
            return;
        }

        auto flight = Flight();
        flight.ray = RayCast(
            Ray(start.vertex, -fluence.direction), cullingOrientationToMask(cache.configuration.cullingOrientation),
            Zero<Size2>(), cache.configuration.maxDistance
        );
        flight.origin = start;
        flight.flux = flux;
        flight.started = meanOf(flux, Raytrace::AllLanes);
        flight.lanes = Raytrace::AllLanes;
        flight.seed = seed;
        flights.clear();
        flights.push_back(flight);
        const auto source = Source{
            lightPoint, distant, sent.light, static_cast<UInt_32>(pair), &caster, &context
        };
        while (!flights.empty())
        {
            const auto next = flights.back();
            flights.pop_back();
            follow(next, source, landed);
        }
    }

    void CausticPhotonTracer::follow(Flight flight, const Source& source, CausticPhotonTree::Photons& landed)
    {
        const auto& context = *source.context;
        const auto mostEvents = min(cache.configuration.maxTraceDepth, MostEvents);
        const auto* const fog = scene.getFog();
        while (true)
        {
            // (its ids are the flight's own, which was copied)
            flight.ray.insideIds = flight.inside && frontfaceCulled(flight.ray) ? flight.media.ids() : nullptr;
            auto hit = SceneIntersection();
            const auto distance = scene.findNearestIntersection(
                flight.ray, flight.origin.object ? &flight.origin : nullptr, hit
            );
            cache.statistics.secondaryRays += One<ASizeT>();
            if (outOfReach(flight.ray, distance))
            {
                cache.statistics.missedSecondaryRays += One<ASizeT>();
                return;
            }
            if (flight.inside)
            {
                flight.flux *=
                    beerLambertTransmittance(Float8(distance), flight.media.innermost()->absorptionLengths);
            }
            else if (fog)
            {
                flight.flux *= spectral::SpectralVector(fog->transmittance(flight.ray.ray, distance));
            }
            if (isDark(flight.flux))
            {
                return;
            }

            // (every object a ray hits is an ObjectShader)
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            const auto& shader = *static_cast<const ObjectShader*>(hit.object);
            shader.bendNormal(hit, flight.ray.ray.direction);
            auto surface = shader.shade(hit, context);

            // It lands on a diffuse surface once it went another way than the shadow rays do. (Inside glass or water
            // the shadow rays of what lies in it pass its surface straight: from one side, which any light is bent by,
            // the photons would have to bring all of it, a pool's whole ground in their noise.)
            const auto diffuse = spectral::spectralMax(surface.diffusion) > Zero<Float>()
                || spectral::spectralMax(surface.translucency) > Zero<Float>();
            const auto arriving = dot3(hit.surfaceNormal, flight.ray.ray.direction) < Zero<Float>();
            if (diffuse && flight.cast && !flight.inside && arriving && (flight.bent || !litStraight(hit, source)))
            {
                landed.push_back({
                    hit.vertex, zeroW(hit.surfaceNormal), zeroW(flight.ray.ray.direction),
                    spectral::Spectrum{select(maskOf(flight.lanes), flight.flux, Zero<spectral::SpectralVector>())},
                    context.heroLambda, source.light, source.pair, static_cast<UInt_32>(std::popcount(flight.lanes)),
                    flight.dispersed
                });
            }

            if (++flight.depth > mostEvents || !sendOn(flight, hit, surface, source))
            {
                return;
            }
            // what is dim goes on by chance
            const auto left = meanOf(flight.flux, flight.lanes);
            if (!(left > Zero<Float>()))
            {
                return;
            }
            if (const auto share = left / (flight.started * DimShare); share < One<Float>())
            {
                const auto chance = sequencePoint2D(
                    deriveSeed(flight.seed, static_cast<UInt_32>(flight.depth)), One<ASizeT>()
                );
                if (y(chance) >= share)
                {
                    return;
                }
                flight.flux /= spectral::SpectralVector(share);
            }
        }
    }

    bool CausticPhotonTracer::litStraight(const SceneIntersection& hit, const Source& source) const noexcept
    {
        const auto toLight = source.distant ? source.lightPoint : zeroW(source.lightPoint - hit.vertex);
        const auto distance = source.distant ? std::numeric_limits<Float>::max() : length3(toLight);
        const auto direction = source.distant ? toLight : normalize3(toLight);
        // (a light behind the surface lights nothing straight)
        return dot3(hit.smoothedNormal, direction) > Zero<Float>()
            && !isDark(scene.straightLight(
                hit, direction, distance, source.light, *source.context, cache.shadowCache, cache.statistics
            ));
    }

    void CausticPhotonTracer::turn(
        Flight& flight, const SceneIntersection& hit, const Float4& direction, const bool inside
    ) const noexcept
    {
        const auto outside = cache.configuration.cullingOrientation;
        flight.ray = RayCast(
            Ray(hit.vertex, direction), cullingOrientationToMask(inside ? -outside : outside),
            Size2(reinterpret_cast<ASizeT>(hit.object), reinterpret_cast<ASizeT>(hit.node)),
            cache.configuration.maxDistance
        );
        flight.origin = hit;
        flight.inside = inside;
    }

    bool CausticPhotonTracer::sendOn(
        Flight& flight, const SceneIntersection& hit, SurfaceShading& surface, const Source& source
    )
    {
        const auto& context = *source.context;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
        const auto& shader = *static_cast<const ObjectShader*>(hit.object);
        const auto direction = flight.ray.ray.direction;
        // Inside glass it finds where it leaves it, and the outside of what lies in there: glass within its glass it
        // enters, by the two indices (RayMedia; a photon whose rays don't cull faces leaves at every face in there)
        const auto id = reinterpret_cast<ASizeT>(hit.object);
        const auto entersWithin = flight.ray.insideIds && flight.media.meet(id, surface);
        const auto leaving = flight.inside && shader.mayTransmit() && !entersWithin;
        // The first thing on its way that sends it another way is its caster: others have photons of their own. What
        // lets it pass straight before that takes its share
        const auto met = flight.cast || hit.object == &source.caster->object();
        const auto transmissive = spectral::spectralMax(surface.transmittance) > Zero<Float>();
        if (!met && !transmissive)
        {
            return false;
        }
        if (!flight.cast && met && !shader.castsCaustics(hit))
        {
            return false;
        }

        const auto side = convert<Float4::VectorBoolType>(leaving);
        const auto normal = select(side, -hit.smoothedNormal, hit.smoothedNormal);
        const auto geometricNormal = select(side, -hit.surfaceNormal, hit.surfaceNormal);
        const auto cosine = max(-dot3v(normal, direction), Zero<Float4>());
        const auto interfaceEta = select(side, yxwz(surface.refractionEta), surface.refractionEta);
        const auto dispersive = transmissive && surface.dispersive;
        const auto dispersed =
            dispersive ? DispersedIndices::of(surface.refractionIndices, leaving) : DispersedIndices{};
        auto fresnel = brdf::surfaceFresnel(surface, transmissive, interfaceEta, dispersed);
        if (transmissive)
        {
            if (const auto film = shader.filmAt(hit, context))
            {
                fresnel = fresnel.filmed(*film);
            }
        }
        const auto roughness = x(surface.roughness);
        const auto roughMirror = roughness > brdf::MirrorRoughness;

        const auto depth = static_cast<UInt_32>(flight.depth);
        const auto chance = sequencePoint2D(deriveSeed(flight.seed, depth), Zero<ASizeT>());
        const auto lobeSeed = deriveSeed(flight.seed, depth + static_cast<UInt_32>(MostEvents) + One<UInt_32>());

        // the mirror direction, or that of one of the lobe's microfacets
        const auto reflectOn = [&](const Float share)
        {
            auto weight = fresnel.reflectance(cosine);
            auto reflected = direction - normal * Float4(Two<Float>() * dot3(normal, direction));
            if (roughMirror)
            {
                Float8 xiX, xiY;
                sequencePoints2D(sequenceOffset2D(lobeSeed), Zero<ASizeT>(), xiX, xiY);
                const auto samples = GGXReflectionLobe(normal, -direction, roughness).sample(xiX, xiY);
                reflected = zeroW(convert<Float4>(aos(samples.directions, Zero<ASizeT>())));
                weight = fresnel.reflectance(Float4(x1(samples.fresnelCosines)))
                    * spectral::SpectralVector(x1(samples.weights));
            }
            if (!(dot3(reflected, geometricNormal) > Zero<Float>()))
            {
                return false;
            }
            flight.flux *= weight
                * spectral::SpectralVector(shadingCorrection(direction, reflected, normal, geometricNormal) / share);
            flight.cast = true;
            flight.bent = true;
            flight.entryNormal = hit.smoothedNormal;
            turn(flight, hit, reflected, flight.inside);
            return true;
        };

        if (!transmissive)
        {
            // a rough surface has the light by its highlight
            return !roughMirror && reflectOn(One<Float>());
        }

        const auto eta = x(interfaceEta);
        const auto refracting = dispersive ? dispersed.refractingLanes(x(cosine)) & flight.lanes
            : One<Float>() - eta * eta * (One<Float>() - x(cosine) * x(cosine)) > Zero<Float>()
                ? flight.lanes
                : Zero<UInt_32>();
        // From outside a rough interface reflects as a highlight does: the photon passes with what that leaves
        const auto mayReflect = met && (leaving || !roughMirror);
        const auto reflectance = clamp(meanOf(fresnel.reflectance(cosine), flight.lanes), Zero<Float>(), One<Float>());
        if (refracting == Zero<UInt_32>())
        {
            return mayReflect && reflectOn(One<Float>());
        }
        auto passing = One<Float>();
        if (mayReflect && fresnel.reflects())
        {
            // one of the two by chance, as its share is
            if (x(chance) < reflectance)
            {
                return reflectOn(reflectance);
            }
            passing = One<Float>() - reflectance;
        }

        // refracted: what the interface and the diffusion leave
        const auto undiffused = One<spectral::SpectralVector>() - surface.diffusion.data;
        const auto left = max(undiffused, Zero<spectral::SpectralVector>())
            / spectral::SpectralVector(max(passing, Epsilon<Float>()));
        const auto rough = brdf::refractedLobeRoughness(roughness, eta) > brdf::MirrorRoughness;
        if (!rough)
        {
            flight.flux *= (One<spectral::SpectralVector>() - fresnel.reflectance(cosine)) * left;
        }
        else
        {
            flight.flux *= left;
        }
        if (leaving)
        {
            const auto bends = bendsLight(flight.entryNormal, hit.smoothedNormal, surface.refractionEta);
            if (!met && bends)
            {
                return false;
            }
            flight.bent = flight.bent || bends;
        }
        else
        {
            flight.entryNormal = hit.smoothedNormal;
            flight.media.enter(RayMedium::of(id, surface, entersWithin ? flight.media.innermost() : nullptr));
        }
        // (it is outside again behind the last of the objects it entered; leaving another one, it stays inside)
        if (leaving)
        {
            flight.media.leave(id);
        }
        const auto staysInside = !flight.media.empty();
        flight.cast = met;
        flight.dispersed = flight.dispersed || flight.lanes != refracting;
        flight.lanes = refracting;

        const auto passOn = [&](Flight& part, const Float4& refracted)
        {
            part.flux *= spectral::SpectralVector(shadingCorrection(direction, refracted, normal, geometricNormal));
            turn(part, hit, refracted, staysInside);
        };

        if (rough)
        {
            Float8 xiX, xiY;
            sequencePoints2D(sequenceOffset2D(lobeSeed), Zero<ASizeT>(), xiX, xiY);
            const auto samples = GGXRefractionLobe(normal, -direction, roughness, eta).sample(xiX, xiY);
            const auto refracted = zeroW(convert<Float4>(aos(samples.directions, Zero<ASizeT>())));
            if (!(dot3(refracted, normal) < Zero<Float>()) || !(dot3(refracted, geometricNormal) < Zero<Float>()))
            {
                return false;
            }
            flight.flux *= (One<spectral::SpectralVector>() - fresnel.reflectance(Float4(x1(samples.fresnelCosines))))
                * spectral::SpectralVector(x1(samples.weights));
            passOn(flight, refracted);
            return true;
        }
        if (!dispersive)
        {
            passOn(flight, zeroW(refractEta(direction, normal, -cosine, Float4(eta))));
            return true;
        }

        // each wavelength by its own index: in as many groups as their directions spread apart
        const auto first = static_cast<ASizeT>(std::countr_zero(refracting));
        const auto last = static_cast<ASizeT>(std::bit_width(refracting)) - One<ASizeT>();
        const auto count = last - first + One<ASizeT>();
        const auto directions = refractEta(
            Float3x8(convert<Float3>(direction)), Float3x8(convert<Float3>(normal)),
            spectral::SpectralVector(-x(cosine)), dispersed.itoT
        );
        const auto spread = length(aos(directions, last) - aos(directions, first));
        const auto groups = clamp(
            static_cast<ASizeT>(vectorization::ceil(spread / SplitChord)), One<ASizeT>(),
            min(count, max(cache.configuration.dispersionRays, One<ASizeT>()))
        );
        const auto whole = flight;
        for (auto group = Zero<ASizeT>(); group < groups; ++group)
        {
            auto part = whole;
            part.lanes = Zero<UInt_32>();
            auto indices = Zero<Float>();
            const auto from = first + group * count / groups;
            const auto to = first + (group + One<ASizeT>()) * count / groups;
            for (auto lane = from; lane < to; ++lane)
            {
                part.lanes |= One<UInt_32>() << lane;
                indices += dispersed.itoT[lane];
            }
            part.dispersed = part.dispersed || groups > One<ASizeT>();
            passOn(
                part, zeroW(refractEta(direction, normal, -cosine, Float4(indices / static_cast<Float>(to - from))))
            );
            if (group + One<ASizeT>() == groups)
            {
                flight = part;
            }
            else
            {
                flights.push_back(part);
            }
        }
        return true;
    }
}
