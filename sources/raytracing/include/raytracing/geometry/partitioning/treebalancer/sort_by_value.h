#pragma once

#include "IndexedValue.h"

#include <vector>

namespace raytracer
{
    // Sorts by ascending value; equal values stay in order.
    void sortByValue(std::vector<IndexedValue>& values);
}
