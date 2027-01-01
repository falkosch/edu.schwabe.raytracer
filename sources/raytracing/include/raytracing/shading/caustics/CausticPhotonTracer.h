#pragma once

#include "CausticPairs.h"
#include "CausticPhotonTree.h"

#include "raytracing/RaytracerCache.h"
#include "raytracing/geometry/SceneIntersection.h"

#include <primitives.h>
#include <span>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class SceneShader;
    struct SpectralContext;
    struct SurfaceShading;

    // Sends photons from the lights at the objects that cast caustics and follows them until they land on diffuse
    // surfaces: one thread's, with its shadow cache and counters
    class CausticPhotonTracer
    {
    public:
        // cache: the thread's; its configuration bounds a photon's way (maxTraceDepth) and what a dispersive surface
        // splits it into (dispersionRays), its seedOffset picks the photons' pattern
        CausticPhotonTracer(
            const SceneShader& scene, std::span<const SpectralContext> contexts, const CausticPairs& pairs,
            RaytracerCache& cache
        ) noexcept;

        // Sends the index-th photon of all, for the pair, and adds what lands. The photons' flux is that of the pair's
        // only photon: each counts by 1 per how many the pair gets (CausticPairs::expectedPicks)
        void send(ASizeT index, ASizeT pair, CausticPhotonTree::Photons& landed);

    private:
        // A photon on its way, or a part of its wavelengths
        struct Flight
        {
            RayCast ray;
            // where it comes from: a surface, or no object at its start in the air
            SceneIntersection origin;
            spectral::SpectralVector flux;
            // its mean flux at its start, by which it is dim
            Float started;
            // what the material it is inside of absorbs
            spectral::SpectralVector absorptionLengths;
            // the object it is inside of (null outside): where it leaves another one in there, a glass ball in water,
            // it stays inside this one, which goes on absorbing, up to this one's own surface
            const ObjectGeometry* medium;
            // the outer normal where it entered the object it is inside of, or reflected there
            Float4 entryNormal;
            UInt_32 lanes;
            UInt_32 seed;
            ASizeT depth;
            bool inside;
            // whether it met its caster, went another way than a shadow ray would, and lost other wavelengths
            bool cast;
            bool bent;
            bool dispersed;
        };

        // The way back to the point of the light it came from
        struct Source
        {
            Float4 lightPoint;
            bool distant;
            UInt_32 light;
            UInt_32 pair;
            const CausticCaster* caster;
            const SpectralContext* context;
        };

        const SceneShader& scene;
        std::span<const SpectralContext> contexts;
        const CausticPairs& pairs;
        RaytracerCache& cache;

        // The parts still to follow: each has wavelengths of its own
        std::vector<Flight, AlignedAllocator<Flight>> flights;

        void follow(Flight flight, const Source& source, CausticPhotonTree::Photons& landed);

        // Whether the light's shadow rays bring the light of a photon that came straight
        [[nodiscard]] bool litStraight(const SceneIntersection& hit, const Source& source) const noexcept;

        // Sends the flight on from the hit; false where it ends there
        [[nodiscard]] bool sendOn(
            Flight& flight, const SceneIntersection& hit, const SurfaceShading& surface, const Source& source
        );

        // Refracts the flight, and leaves the parts whose wavelengths part from it to the flights
        [[nodiscard]] bool refractOn(
            Flight& flight, const SceneIntersection& hit, const SurfaceShading& surface, const Float4& normal,
            Float eta, bool rough, UInt_32 lobeSeed
        );

        // The flight's ray on from the hit in the direction; inside: into or on within the object
        void turn(Flight& flight, const SceneIntersection& hit, const Float4& direction, bool inside) const noexcept;
    };
}
