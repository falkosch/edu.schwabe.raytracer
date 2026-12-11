#pragma once

namespace scenemodel
{
    // The space a colour was picked in (Color::values)
    enum class ColorSpace
    {
        // Display-encoded sRGB, 0 to 1 per channel (#rrggbb in scene files)
        SRGB,
        // Scene-linear sRGB: the Rec. 709 primaries and D65 white the raytracer works in
        LinearSRGB,
        // CIE 1931 XYZ tristimulus values
        XYZ,
        // CIE xy chromaticity and luminance Y
        XyY,
        // Hue in degrees, saturation (0 to 1) and value of linear sRGB
        HSV,
        // A Planck radiator: its temperature in Kelvin in values[0]
        Blackbody,
        // CIE standard illuminant D65 (daylight)
        D65,
        // CIE standard illuminant A (tungsten)
        IlluminantA,
        // A lamp's spectrum (Color::lamp): a gas discharge's lines, a fluorescent, high pressure discharge or LED lamp
        Lamp,
        // A Gaussian band: its peak wavelength in nm in values[0], its full width at half maximum in nm in values[1] (0
        // for a line: a laser)
        NarrowBand,
        // A measured spectrum (Color::spectrum): a reflectance or transmittance by wavelength, its colour the one under
        // D65. A surface reflects it, a gel lets it pass, a light of it emits D65 through it
        Spectrum,
        // A measured emission (Color::spectrum): a light's spectral power by wavelength (a lamp's data sheet, the CIE's
        // daylight illuminants), linear between its values and 0 beyond them, at luminance 1 as the other spectral
        // spaces. A light of it emits it; what isn't a light takes its colour
        Emission,
    };
}
