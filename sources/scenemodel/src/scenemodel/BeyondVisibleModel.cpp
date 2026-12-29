#include "scenemodel/BeyondVisibleModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    bool BeyondVisibleModel::operator==(const BeyondVisibleModel& other) const
    {
        return nearInfrared == other.nearInfrared && ultraviolet == other.ultraviolet
            && (spectrum == other.spectrum || (spectrum && other.spectrum && *spectrum == *other.spectrum));
    }

    bool BeyondVisibleModel::empty() const noexcept
    {
        return !nearInfrared && !ultraviolet && !spectrum;
    }

    bool BeyondVisibleModel::tellsNearInfrared() const noexcept
    {
        if (!spectrum)
        {
            return nearInfrared.has_value();
        }
        return !spectrum->values.empty()
            && spectrum->first + spectrum->step * static_cast<Float>(spectrum->values.size() - One<ASizeT>())
                   > static_cast<Float>(750);
    }

    bool BeyondVisibleModel::tellsUltraviolet() const noexcept
    {
        return spectrum ? !spectrum->values.empty() && spectrum->first < static_cast<Float>(380)
                        : ultraviolet.has_value();
    }

    SpectrumTable BeyondVisibleModel::table() const
    {
        if (spectrum)
        {
            return *spectrum;
        }
        // from where the ultraviolet's level counts to where the near infrared's does; a side without one isn't asked
        const auto either = nearInfrared ? *nearInfrared : ultraviolet.value_or(Zero<Float>());
        return SpectrumTable{
            {}, static_cast<Float>(420), static_cast<Float>(260),
            {ultraviolet.value_or(either), nearInfrared.value_or(either)}
        };
    }
}
