#pragma once

#include "MeshMaterial.h"

#include <string>
#include <string_view>
#include <vector>

namespace raytracer
{
    // Reads the text of an OBJ file's material library (MTL): newmtl (a material's name, which may hold blanks), Kd,
    // Ks and Ke (r g b, or one number for all three), Ns, Ni, d or Tr (1 - d), illum, Pr, Pm and the images map_Kd,
    // map_Ke, map_Pr, map_Pm, map_d (the opacity: cutouts) and map_Bump, map_bump, bump or norm (a normal map): the
    // file's name, which may hold blanks, after its options, of which -imfchan (the channel of map_Pr, map_Pm and
    // map_d: r, g, b, m or l) and -bm (the normal map's strength) are read and the others skipped. Empty lines,
    // comments (from a # to the line's end), other statements and those before the first newmtl are skipped. False,
    // with the reason in error and no materials, where a number of these statements doesn't read.
    [[nodiscard]] bool parseMTL(std::string_view text, std::vector<MeshMaterial>& materials, std::string& error);
}
