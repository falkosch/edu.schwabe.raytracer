#pragma once

namespace scenemodel
{
    enum class LightType
    {
        // A point at its position: hard shadows
        Point,
        // A glowing sphere of its radius around its position: soft shadows
        Sphere,
        // A box of its size around its position, rotated, glowing from its emitting faces: soft shadows (a softbox,
        // a light bar, a ceiling panel)
        Box,
        // A distant light like the sun, from its direction: no falloff, soft shadows by its angular radius
        Directional,
        // A luminaire at its position aimed at its target: an emitter behind a shutter in a black hull (SpotModel), a
        // beam with a soft edge from their sizes, soft shadows by the emitter's size
        Spot,
        // A glowing disc of its radius at its position, rotated, its front along y (or both sides): soft shadows (a
        // round panel, a ceiling disc)
        Disc,
        // A glowing cylinder of its radius and length at its position along y, rotated: soft shadows (a fluorescent or
        // LED tube)
        Tube,
        // A glowing form of an object (but the plane) at its position, scaled and rotated like one: soft shadows (a
        // ring lamp, a bulb, a panel with round edges, a lampshade)
        Form,
        // A point at its position aimed at its target (rolled), its intensity by the direction from a measured profile
        // (an IES file): hard shadows
        Photometric,
    };
}
