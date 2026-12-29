#pragma once

#include "SpectrumTable.h"

#include <vectorization.h>

#include <memory>
#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // What a material's colour is beyond the visible, where the camera's sensors look: a picked colour tells nothing
    // about it (leaves are bright in the near infrared, black cotton is, black rubber isn't), and without this it goes
    // on as it ends at the red and the violet. Either a level per side or a measured spectrum. The observer's image
    // doesn't change by it
    struct BeyondVisibleModel
    {
        // From 750 nm on, and below 380 nm: 0 to 1, none to go on as the colour ends
        std::optional<Float> nearInfrared;
        std::optional<Float> ultraviolet;
        // A measured reflectance (or transmittance) in place of the levels, on the sides that it reaches (table)
        std::shared_ptr<const SpectrumTable> spectrum;

        // Compares the spectra by content
        [[nodiscard]] bool operator==(const BeyondVisibleModel& other) const;

        // Whether it says anything
        [[nodiscard]] bool empty() const noexcept;

        // Whether it tells the colour in the near infrared, and in the ultraviolet: a level, or a spectrum that goes on
        // beyond the red edge's end at 750 nm, or begins below 380 nm
        [[nodiscard]] bool tellsNearInfrared() const noexcept;
        [[nodiscard]] bool tellsUltraviolet() const noexcept;

        // The values as one table: the spectrum, or the levels, each held on its side
        [[nodiscard]] SpectrumTable table() const;
    };
}
