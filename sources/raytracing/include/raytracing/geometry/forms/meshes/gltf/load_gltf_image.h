#pragma once

#include <vectorization.h>

#include <string>
#include <vector>

namespace raytracer
{
    // The bytes of an image of a glTF file as the file has them (a PNG or JPEG file's: decodeCodedImage), by its index:
    // from the file itself (a buffer view, a data URI) or a file beside it; one that isn't there is looked for in
    // imageFolder (which ends in a slash), by its name without its folders. False, with the reason in error, where the
    // file has no such image or it doesn't read.
    [[nodiscard]] bool loadGltfImage(
        const std::string& filename, vectorization::ASizeT image, const std::string& imageFolder,
        std::vector<unsigned char>& bytes, std::string& error
    );
}
