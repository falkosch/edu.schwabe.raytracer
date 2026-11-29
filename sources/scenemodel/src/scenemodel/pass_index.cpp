#include "scenemodel/pass_index.h"
#include "../stdafx.h"

namespace scenemodel
{
    UInt_32 objectPassIndex(const ASizeT objectIndex)
    {
        return static_cast<UInt_32>(objectIndex) + One<UInt_32>();
    }

    UInt_32 lightPassIndex(const ASizeT lightIndex)
    {
        return LightPassIndexFlag | static_cast<UInt_32>(lightIndex);
    }

    std::optional<ASizeT> objectOfPassIndex(const UInt_32 passIndex)
    {
        if (passIndex == Zero<UInt_32>() || (passIndex & LightPassIndexFlag) != Zero<UInt_32>())
        {
            return std::nullopt;
        }
        return static_cast<ASizeT>(passIndex - One<UInt_32>());
    }

    std::optional<ASizeT> lightOfPassIndex(const UInt_32 passIndex)
    {
        if ((passIndex & LightPassIndexFlag) == Zero<UInt_32>())
        {
            return std::nullopt;
        }
        return static_cast<ASizeT>(passIndex & ~LightPassIndexFlag);
    }
}
