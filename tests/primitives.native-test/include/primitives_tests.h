#pragma once

#include <CppUnitTest.h>
using namespace Microsoft::VisualStudio::CppUnitTestFramework;
#include <mixed_precision_assert.h>

#include <primitives.h>
using namespace vectorization;
using namespace primitives;

#include <limits>

namespace primitives::test
{
    // Assert also of float literals and Floats in the high-precision build
    using Assert = test_support::Assert;
}
