#pragma once

#include "../../shading/water/WaterWaves.h"
#include "../../shading/water/WaveWalk.h"
#include "Form.h"
#include "LevelTop.h"

#include <memory>
#include <optional>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A form filled with water whose level top has waves (WaterWaves): a sea as a plane, a pool as a box, a puddle as a
    // disc. The waves stand out of the water, before what is behind them, and the walls below are as high as they are
    // there. They lie in the scene, so the form knows its place in it, and all water is one. The top's hits have the
    // surface of those waves that a ray sees by their height (WaveWalk) as their surface normal; their smoothed one and
    // their texture coordinates are the still water's: a material's waves (WaterWavesShader) give it all slopes
    class WavyForm final : public Form
    {
    public:
        // body: the form of the still water; top: its level top (LevelTop::of); modelMatrix: its place in the scene
        WavyForm(
            std::unique_ptr<const Form> body, const LevelTop& top, std::shared_ptr<const WaterWaves> waves,
            const MFloat4x4& modelMatrix
        ) noexcept;

        ~WavyForm() override;

        // The level top of a form in the scene, whose vertical axis is y, if it has one
        [[nodiscard]] static std::optional<LevelTop>
        topOf(const Form& form, const MFloat4x4& modelMatrix) noexcept;

        [[nodiscard]] const Form& getBody() const noexcept;
        [[nodiscard]] const std::shared_ptr<const WaterWaves>& getWaves() const noexcept;

        // The still water's level in the scene
        [[nodiscard]] Float getLevel() const noexcept;

        [[nodiscard]] bool isInfinite() const noexcept override;

        [[nodiscard]] std::optional<PlaneReach> planeReach() const noexcept override;

        AxisAlignedBoundingBox getBounding() const noexcept override;

        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] bool isSolid() const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        void findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept override;

        void spanIntersection(
            const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

    private:
        // Where a ray enters or leaves the water: through the waves with these slopes, or through the body's surface of
        // this number
        struct Bound
        {
            Float distance;
            UInt_32 surface;
            bool enters;
            Float4 slopes;
        };

        // Calls visit with each of them in their order along the ray, until it says no
        template <typename Visit>
        void overBounds(const RayCast& rayCast, const FacetIntersection* origin, Visit&& visit) const noexcept;

        // Whether a ray that starts anywhere starts in the water
        [[nodiscard]] bool isInside(const RayCast& rayCast) const noexcept;

        // The ray in the body stretched up to the highest waves
        [[nodiscard]] RayCast inBody(const RayCast& rayCast) const noexcept;

        // The walk over the waves of a ray of the form's space, and how much longer it is in the scene
        [[nodiscard]] WaveWalk walkOf(const RayCast& rayCast, Float seenBy, Float& perLengthOut) const noexcept;

        // The waves' unit normal in the form's space, out of the water
        [[nodiscard]] Float4 normalOf(const Float4& slopes) const noexcept;

        void surfaceAt(const RayCast& rayCast, const Bound& bound, FacetIntersection& intersectionOut) const noexcept;

        // The point of the still water's top under or over one
        [[nodiscard]] Float4 onTop(const Float4& point) const noexcept;

        [[nodiscard]] Float
        firstSeen(const RayCast& rayCast, const FacetIntersection* origin, FacetIntersection& intersectionOut)
            const noexcept;

        std::unique_ptr<const Form> body;
        // what the body bounds sideways: itself, or for a disc the cylinder around it; null for a plane
        std::unique_ptr<const Form> cylinder;
        const Form* outline{};
        LevelTop top;
        std::shared_ptr<const WaterWaves> waves;
        // the form's space in the scene, transposed (the vectors before it), and the still water's level there
        MFloat4x4 toScene;
        Float level;
        // how far the waves reach from the still water in the form's space
        Float reach;
        // the heights along the axis in the outline per those in the stretched body, and what they are more
        Float stretch;
        Float shift;
    };
}
