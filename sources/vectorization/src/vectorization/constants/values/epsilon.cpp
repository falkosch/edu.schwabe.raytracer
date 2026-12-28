#include "vectorization/constants/values/epsilon.h"

#include "vectorization/constants/packed_constant.h"
#include "vectorization/constants/values/half.h"
#include "vectorization/constants/values/one.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

#include <logging.h>

#include <cassert>
#include <limits>
#include <sstream>
#include <string>

static const auto Log = logging::scope("Epsilon");

namespace vectorization
{
    namespace
    {
        template <typename T>
        [[nodiscard]] T benchmarkMachineEpsilon() noexcept
        {
            T f = One<T>();
            T e = f;
            while (f + One<T>() != One<T>())
            {
                e = f;
                f *= Half<T>();
            }
            assert(e == std::numeric_limits<T>::epsilon());
            Log.info([name = std::string(typeid(T).name()), e]
            {
                // std::to_string uses fixed notation with 6 decimals, which prints these as 0.000000
                std::ostringstream message;
                message << "Machine epsilon for " << name << " is " << e;
                return message.str();
            });
            return e;
        }
    }

    // Measured once at the start, for the log; the functions return the standard library's value, which is the same
    [[maybe_unused]] const Float_32 MeasuredEpsilon_Float_32 = benchmarkMachineEpsilon<Float_32>();
    [[maybe_unused]] const Float_64 MeasuredEpsilon_Float_64 = benchmarkMachineEpsilon<Float_64>();

    template <>
    Float_32 Epsilon<Float_32>() noexcept
    {
        return x(Epsilon<PackedFloat4_128>());
    }

    template <>
    Float_64 Epsilon<Float_64>() noexcept
    {
        return x(Epsilon<PackedFloat2_128>());
    }

    template <>
    PackedFloat2_128 Epsilon<PackedFloat2_128>() noexcept
    {
        return packedConstant<PackedFloat2_128, std::numeric_limits<Float_64>::epsilon()>();
    }

    template <>
    PackedFloat4_128 Epsilon<PackedFloat4_128>() noexcept
    {
        return packedConstant<PackedFloat4_128, std::numeric_limits<Float_32>::epsilon()>();
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <>
    PackedFloat4_256 Epsilon<PackedFloat4_256>() noexcept
    {
        return packedConstant<PackedFloat4_256, std::numeric_limits<Float_64>::epsilon()>();
    }

    template <>
    PackedFloat8_256 Epsilon<PackedFloat8_256>() noexcept
    {
        return packedConstant<PackedFloat8_256, std::numeric_limits<Float_32>::epsilon()>();
    }
#endif
}
