#pragma once

#include "CloudLayerParameters.h"
#include "CloudNoises.h"

#include <vectorization.h>

#include <memory>

namespace raytracer::sky
{
    using namespace vectorization;

    // A layer of clouds: how dense it is where, 8 places at a time, by the noises of its seed. A field, the sum of
    // noises from its largest gatherings down to its smallest billows, less the higher up; cloud is where it is above
    // a threshold, which the layer finds by looking at the field, so that it covers the share of the sky it is asked
    // to. What is smaller than a ray's width fades out of the sum
    class CloudLayer
    {
    public:
        // noises: those of the parameters' seed
        CloudLayer(const CloudLayerParameters& parameters, std::shared_ptr<const CloudNoises> noises);

        [[nodiscard]] const CloudLayerParameters& getParameters() const noexcept;
        [[nodiscard]] const std::shared_ptr<const CloudNoises>& getNoises() const noexcept;

        // Whether it is the layer of the parameters
        [[nodiscard]] bool shows(const CloudLayerParameters& other) const noexcept;

        // Whether there are any clouds
        [[nodiscard]] bool empty() const noexcept;

        // Of a thick kind: how much of the light its clouds take per metre at the places (their height above the
        // ground in y), seen by a ray that is so wide there; detailed: with the smallest billows
        [[nodiscard]] Float8 extinction(const Float3x8& places, Float width, bool detailed) const noexcept;

        // Of a thick kind: whether there may be clouds at any of the places, for less work
        [[nodiscard]] bool mayHold(const Float3x8& places, Float width) const noexcept;

        // Of a thin kind: its optical depth straight through at the places (y doesn't count)
        [[nodiscard]] Float8 depth(const Float3x8& places, Float width) const noexcept;

        // The optical depth that light on its way from outside to the places has passed, from the unit direction
        [[nodiscard]] Float8 depthTowards(const Float3x8& places, const Float4& direction) const noexcept;

        // The share of the light from straight above that passes on average without a turn
        [[nodiscard]] Float meanTransmittance() const noexcept;

    private:
        CloudLayerParameters parameters;
        std::shared_ptr<const CloudNoises> noises;
        // what a cloud's middle takes per metre, or a thin layer's straight through
        Float most;
        Float threshold;
        Float transmittance;

        // The places as the noises see them, in clouds: x along the wind, z across it
        [[nodiscard]] Float3x8 inClouds(const Float3x8& places) const noexcept;

        // The field at places in clouds; heights: within the layer, 0 at its base, 1 at its top; detailedFrom: where
        // the field of the large noises is above it, at any of the places, the small ones come on top
        [[nodiscard]] Float8
        thickField(const Float3x8& places, const Float8& heights, Float width, Float detailedFrom) const noexcept;
        // The field of the large noises that the small ones may bring up to the threshold
        [[nodiscard]] Float leastField() const noexcept;
        [[nodiscard]] Float8 thinField(const Float3x8& places, Float width) const noexcept;

        // What the fields come to: how much is taken per metre, and a thin layer's optical depth
        [[nodiscard]] Float8 extinctionOf(const Float8& field, const Float8& heights) const noexcept;
        [[nodiscard]] Float8 depthOf(const Float8& field) const noexcept;

        // Finds the threshold and the mean transmittance
        void survey();
    };
}
