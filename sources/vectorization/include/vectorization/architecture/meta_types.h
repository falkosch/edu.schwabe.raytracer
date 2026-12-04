#pragma once

#include "compiler_intrinsics.h"

namespace vectorization {
  struct VectorSizes {
    static constexpr ASizeT TooSmall = 0;
    static constexpr ASizeT X = 1;
    static constexpr ASizeT Y = 2;
    static constexpr ASizeT Z = 3;
    static constexpr ASizeT W = 4;
    static constexpr ASizeT AboveW = 5;

    static constexpr ASizeT X1 = 1;
    static constexpr ASizeT X2 = 2;
    static constexpr ASizeT X3 = 3;
    static constexpr ASizeT X4 = 4;
    static constexpr ASizeT X5 = 5;
    static constexpr ASizeT X6 = 6;
    static constexpr ASizeT X7 = 7;
    static constexpr ASizeT X8 = 8;
    static constexpr ASizeT AboveX8 = 9;

    static constexpr ASizeT X9 = 9;
    static constexpr ASizeT X10 = 10;
    static constexpr ASizeT X11 = 11;
    static constexpr ASizeT X12 = 12;
    static constexpr ASizeT X13 = 13;
    static constexpr ASizeT X14 = 14;
    static constexpr ASizeT X15 = 15;
    static constexpr ASizeT X16 = 16;
    static constexpr ASizeT AboveX16 = 17;

    static constexpr ASizeT X17 = 17;
    static constexpr ASizeT X18 = 18;
    static constexpr ASizeT X19 = 19;
    static constexpr ASizeT X20 = 20;
    static constexpr ASizeT X21 = 21;
    static constexpr ASizeT X22 = 22;
    static constexpr ASizeT X23 = 23;
    static constexpr ASizeT X24 = 24;
    static constexpr ASizeT X25 = 25;
    static constexpr ASizeT X26 = 26;
    static constexpr ASizeT X27 = 27;
    static constexpr ASizeT X28 = 28;
    static constexpr ASizeT X29 = 29;
    static constexpr ASizeT X30 = 30;
    static constexpr ASizeT X31 = 31;
    static constexpr ASizeT X32 = 32;
    static constexpr ASizeT AboveX32 = 33;
  };

  struct VectorIndices {
    static constexpr ASizeT X = 0;
    static constexpr ASizeT Y = 1;
    static constexpr ASizeT Z = 2;
    static constexpr ASizeT W = 3;
    static constexpr ASizeT AboveW = 4;

    static constexpr ASizeT X1 = 0;
    static constexpr ASizeT X2 = 1;
    static constexpr ASizeT X3 = 2;
    static constexpr ASizeT X4 = 3;
    static constexpr ASizeT X5 = 4;
    static constexpr ASizeT X6 = 5;
    static constexpr ASizeT X7 = 6;
    static constexpr ASizeT X8 = 7;
    static constexpr ASizeT AboveX8 = 8;

    static constexpr ASizeT X9 = 8;
    static constexpr ASizeT X10 = 9;
    static constexpr ASizeT X11 = 10;
    static constexpr ASizeT X12 = 11;
    static constexpr ASizeT X13 = 12;
    static constexpr ASizeT X14 = 13;
    static constexpr ASizeT X15 = 14;
    static constexpr ASizeT X16 = 15;
    static constexpr ASizeT AboveX16 = 16;

    static constexpr ASizeT X17 = 16;
    static constexpr ASizeT X18 = 17;
    static constexpr ASizeT X19 = 18;
    static constexpr ASizeT X20 = 19;
    static constexpr ASizeT X21 = 20;
    static constexpr ASizeT X22 = 21;
    static constexpr ASizeT X23 = 22;
    static constexpr ASizeT X24 = 23;
    static constexpr ASizeT X25 = 24;
    static constexpr ASizeT X26 = 25;
    static constexpr ASizeT X27 = 26;
    static constexpr ASizeT X28 = 27;
    static constexpr ASizeT X29 = 28;
    static constexpr ASizeT X30 = 29;
    static constexpr ASizeT X31 = 30;
    static constexpr ASizeT X32 = 31;
    static constexpr ASizeT AboveX32 = 32;
  };

  // Vector bit mask
  struct VectorBits {
    static constexpr ASizeT None = 0;
    static constexpr ASizeT X = 1;
    static constexpr ASizeT Y = 2;
    static constexpr ASizeT Z = 4;
    static constexpr ASizeT W = 8;
    static constexpr ASizeT AboveW = 16;

    static constexpr ASizeT X1 = 1;
    static constexpr ASizeT X2 = 2;
    static constexpr ASizeT X3 = 4;
    static constexpr ASizeT X4 = 8;
    static constexpr ASizeT X5 = 16;
    static constexpr ASizeT X6 = 32;
    static constexpr ASizeT X7 = 64;
    static constexpr ASizeT X8 = 128;
    static constexpr ASizeT AboveX8 = 256;
  };

  /// Reflects the packed-type of the given typename TValueType
  template <typename TValueType, ASizeT TElements>
  struct PackedTypes {
    static constexpr ASizeT Elements = TElements;
    using ValueType = TValueType;
    using Type = void;
  };

  /// Reflects the integer-based boolean-type of the given typename TValueType
  template <typename TValueType>
  struct BoolTypes {
    using ValueType = TValueType;
    using Type = void;
  };
}
