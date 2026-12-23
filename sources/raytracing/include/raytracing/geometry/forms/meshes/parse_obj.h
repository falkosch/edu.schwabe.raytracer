#pragma once

#include "ObjModel.h"

#include <string>
#include <string_view>

namespace raytracer
{
    // Reads the text of a Wavefront OBJ file: v (x y z), vt (u and v), vn (x y z), f (three corners or more, each
    // v, v/vt, v//vn or v/vt/vn, counted from 1 or, below 0, back from the last one read; more than three as a fan),
    // usemtl (the material of the faces after it), mtllib (one file name, which may hold blanks) and s (the smoothing
    // group of the faces after it, "off" or 0 for none). Empty lines, comments (from a # to the line's end) and other
    // statements (o, g, l, p, ...) are skipped, as what follows a statement's numbers. False, with the reason in error
    // and an empty model, where a number doesn't read, a face has fewer than three corners or names something that
    // isn't there (yet), or the file has no faces.
    [[nodiscard]] bool parseOBJ(std::string_view text, ObjModel& model, std::string& error);
}
