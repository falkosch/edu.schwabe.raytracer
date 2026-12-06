#include "raytracing/common/load_exr.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"

#include <cstdlib>
#include <logging.h>
#include <tinyexr.h>

static const auto Log = logging::scope("EXR");

namespace raytracer
{
    std::unique_ptr<HDRImage> loadEXR(const std::string& filename)
    {
        // RGBA floats per pixel (A 1 without an alpha channel), the top row first; malloc'ed
        float* rgba = nullptr;
        auto width = Zero<int>();
        auto height = Zero<int>();
        const char* error = nullptr;
        if (LoadEXR(&rgba, &width, &height, filename.c_str(), &error) != TINYEXR_SUCCESS)
        {
            const std::string message = error ? error : "unknown error";
            FreeEXRErrorMessage(error);
            Log.error([fn = filename, message] { return "loading " + fn + " failed: " + message; });
            return nullptr;
        }
        if (width <= Zero<int>() || height <= Zero<int>())
        {
            std::free(rgba);
            Log.error([fn = filename] { return "File " + fn + " has no pixels"; });
            return nullptr;
        }

        constexpr ASizeT RGBAChannels = 4;
        const auto columns = static_cast<ASizeT>(width);
        const auto rows = static_cast<ASizeT>(height);
        auto loaded = std::make_unique<HDRImage>(Size2(columns, rows));
        auto* const texels = loaded->getData();
        for (auto row = Zero<ASizeT>(); row < rows; ++row)
        {
            const auto* const scanline = rgba + RGBAChannels * (rows - One<ASizeT>() - row) * columns;
            for (auto column = Zero<ASizeT>(); column < columns; ++column)
            {
                const auto* const pixel = scanline + RGBAChannels * column;
                texels[row * columns + column] = Float4(
                    static_cast<Float>(pixel[0]), static_cast<Float>(pixel[1]), static_cast<Float>(pixel[2]),
                    Zero<Float>()
                );
            }
        }
        std::free(rgba);

        Log.info([fn = filename, columns, rows]
        {
            return "Image " + fn + "; " + std::to_string(columns) + "x" + std::to_string(rows) + " loaded.";
        });
        return loaded;
    }
}
