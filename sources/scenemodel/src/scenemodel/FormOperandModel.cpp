#include "scenemodel/FormOperandModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool sameMembers(const FormOperandModel& a, const FormOperandModel& b) noexcept
        {
            // the bindings name every member: a new one doesn't compile until it is compared here
            const auto& [form, placement, count, spacing, material] = a;
            const auto& [otherForm, otherPlacement, otherCount, otherSpacing, otherMaterial] = b;
            return form == otherForm && placement == otherPlacement && count == otherCount
                && allTrue(spacing == otherSpacing) && material == otherMaterial;
        }
    }

    ASizeT FormOperandModel::copies() const noexcept
    {
        auto copies = One<ASizeT>();
        for (const auto along : count)
        {
            copies *= static_cast<ASizeT>(std::max(along, 1));
        }
        return copies;
    }

    bool FormOperandModel::operator==(const FormOperandModel& other) const noexcept
    {
        return sameMembers(*this, other);
    }
}
