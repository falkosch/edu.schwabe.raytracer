#pragma once

#include "MeshMaterial.h"

#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
    // Reads the text of an OBJ file's material library (MTL): newmtl (a material's name, which may hold blanks), Kd,
    // Ks and Ke (r g b, or one number for all three), Ns, Ni, d or Tr (1 - d), illum, Pr, Pm and the images map_Kd,
    // map_Ke and map_Pr (the file's name, which may hold blanks, after its options, which are skipped). Empty lines,
    // comments (from a # to the line's end), other statements and those before the first newmtl are skipped. False,
    // with the reason in error and no materials, where a number of these statements doesn't read.
    [[nodiscard]] bool parseMTL(std::string_view text, std::vector<MeshMaterial>& materials, std::string& error);
}
