#pragma once

#include "EXRPixelType.h"

#include <string>

namespace raytracer
{
    class HDRImage;
    class SpectralImage;

    // Saves x, y and z of each pixel as an OpenEXR file's R, G and B channels (tinyexr): one part of scanlines, the top
    // row first, ZIP compressed, as half or 32-bit floats
    [[nodiscard]] bool saveEXR(const HDRImage& image, const std::string& filename, EXRPixelType pixelType);

    // Saves a spectral image as an OpenEXR file in the layout of Fichet, Pacanowski and Wilkie 2021 ("An OpenEXR Layout
    // for Spectral Images", JCGT 10(3)), as saveEXR does otherwise (32-bit floats): an emissive image without
    // polarization, the bins as the channels S0.405nm to S0.755nm (each named by its middle; the layout's default
    // filter of a bin, a gate between the middles of its neighbours, is the bin itself), the attributes
    // spectralLayoutVersion "1.0" and emissiveUnits "W.m^-2.sr^-1", and the image rgb (the render's sRGB-linear one,
    // of the same resolution) as R, G and B for viewers that know no spectra. The bins are spectral radiance per nm in
    // the units of the RGB image: their values per the integral of y-bar over 380 to 780 nm (106.86 nm), so that the
    // layout's conversion (the integrals of the spectrum and the CIE 1931 functions, then XYZ to sRGB) gives a flat
    // spectrum the luminance of the renderer's (1 for a flat 1), and the R, G and B channels within the bins' error
    [[nodiscard]] bool saveSpectralEXR(const SpectralImage& image, const HDRImage& rgb, const std::string& filename);
}
