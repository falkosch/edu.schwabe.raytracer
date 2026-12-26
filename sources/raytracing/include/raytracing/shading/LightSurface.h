#pragma once

#include "../common/HDRImage.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    struct LightInfo;

    // What a box, disc, tube or form light's glowing surface does to its radiance (LightInfo::surface): images on it, a
    // honeycomb grid in front of it, and a falloff of its glow towards its edge as seen.
    // An image is a factor of the radiance per linear sRGB channel by the point, as a screen, a slide or a stained
    // panel has it. A box light has an
    // image per face (LightInfo::faceIndex; a rectangle's, a box without an extent along an axis, is that of its
    // positive face where that emits, else its negative one's, seen mirrored from the other side): seen from outside,
    // u runs to the right and v up on the faces around the box's y axis; on the top u along the box's x and v against
    // its z, on the bottom v along its z (as seen from below). A disc's image lies in its square, u
    // along tangentU and v along tangentV (as seen from its front); a tube's wraps its side, u around the axis from
    // -tangentU on and v along it, and its caps glow plainly. A surface without an image glows plainly (the factor 1).
    // The image's values count up to `most` (1 for a transmission, which only takes light away), times the image's
    // scale: 1 over its mean (meanOf) keeps the light's power, as a screen's image spreads it.
    // A form light's image (index 0) lies on its form by the form's own texture coordinates (a sphere's around its
    // axis, a mesh file's, a CSG form's operands'), repeated; its rotation shifts it along u. Its samples take the
    // factor where their rays meet the form; no honeycomb, and no points by the image's brightness.
    // The images may be turned on the surface (setRotation): counterclockwise as seen from outside about each face's
    // middle, in the face's coordinates (a quarter turn fits a rectangle's image to it again); what a turned image
    // doesn't cover of its face is black; a tube's image turns about its axis.
    // The honeycomb (a softbox's grid; a box's faces, a disc, and a tube's side and caps) lets light of a direction
    // pass as a spot's
    // does (SpotLightGeometry::honeycombSlope): by max(0, 1 - slope |tan_u|) * max(0, 1 - slope |tan_v|), the
    // direction's slopes along the face's sides against its normal (on a tube's side along and around its axis
    // against the normal there); it only takes light away.
    // The falloff is a glow that is brighter where the surface faces the viewer, as a light bulb's middle: the radiance
    // times (n + 2) / 2 cos^n of the angle to the surface's normal, n the falloff, which keeps the light's power for
    // every n (0: Lambertian, as bright from everywhere). On a form light the normal is the form's smoothed one, on the
    // side that is seen, found by the ray that finds its texture coordinates.
    // Points by the images' brightness (spreadByImages): a table of cells over the light's glowing parts (a box's
    // emitting faces, a disc's square, a tube's side and its two caps' squares), an image's texels (pooled to at most
    // MaxCells along a side) each weighed by its largest channel times its area, a plain part as one cell. samplePoints
    // picks a part and a column by one coordinate of a sample and a row by the other, and a point evenly in the cell:
    // its density per area is the cell's share per its area (densitiesAt). A light samples half of its points this
    // way and half by its form factor, each weighed by the density of the mixture, so a small bright part of a dark
    // image gets half the rays.
    struct LightSurface
    {
        static constexpr ASizeT MaxImages = 6;

        // The factors at 8 points as the light's samples carry them: their largest channel, and the factor per that
        // (the colour whose largest channel is 1; white where the image has no colours)
        struct Factors
        {
            Float8 peaks;
            Float3x8 colors;
        };

        // Points of the glowing surface relative to the light's position, the surface's outward unit normals there
        // and the points' densities per area; 0 for a point that isn't one of the surface (in a disc's square beyond
        // its circle)
        struct Points
        {
            Float3x8 fromCenter;
            Float3x8 normals;
            Float8 densities;
        };

        // The most cells along a side of an image's table: finer images pool their texels
        static constexpr ASizeT MaxCells = 256;

        // The most an image's value counts as
        Float most;

        // The honeycomb's cell depth per its width: light at the angle atan(1 / slope) from a face's normal and
        // beyond doesn't pass; 0 for none
        Float honeycombSlope;

        // The exponent of the cosine by which the glow falls off towards the surface's edge as seen; 0 for an even glow
        Float falloff;

        explicit LightSurface(
            Float most = Infinity<Float>(), Float honeycombSlope = Zero<Float>(), Float falloff = Zero<Float>()
        ) noexcept;

        // The image of a face (the first for a disc or a tube), not owned: the resources', which outlive the light;
        // null for none
        void setImage(ASizeT index, const HDRImage* image, Float scale) noexcept;
        [[nodiscard]] const HDRImage* getImage(ASizeT index) const noexcept;

        // The angle in radians by which the images are turned on the surface (0: upright); set before spreadByImages
        void setRotation(Float radians) noexcept;
        [[nodiscard]] Float getRotation() const noexcept;
        [[nodiscard]] Float getScale(ASizeT index) const noexcept;

        // Whether any image's channels differ: the light's spectrum takes the factor's colour then
        [[nodiscard]] bool isColored() const noexcept;

        // Whether only the falloff tells the surface's points apart (no image, no honeycomb): the factors of a few
        // points give their mean then, and a light that is wholly hidden or seen needs no more shadow rays
        [[nodiscard]] bool onlyFallsOff() const noexcept;

        // The most a factor's largest channel gets, at least 1 (a plain surface's), with a falloff straight ahead
        [[nodiscard]] Float radianceBound() const noexcept;

        // Every lane of factorsAt
        static constexpr UInt_32 AllLanes = 0xff;

        // The factors at points of the light's glowing surface, relative to its position, for the light they send in
        // the unit directions `towards`. Only the lanes whose bits `lanes` has are asked for: a form light's points
        // take a ray test each, and the hits of diffuse rays sample one or two of a block's (the others hold any
        // factor)
        [[nodiscard]] Factors factorsAt(
            const LightInfo& light, const Float3x8& fromCenter, const Float3x8& towards, UInt_32 lanes = AllLanes
        ) const noexcept;

        // The factor at one point: its colour (the largest channel 1), in w its largest channel
        [[nodiscard]] Float4
        factorAt(const LightInfo& light, const Float4& fromCenter, const Float4& toward) const noexcept;

        // An image whose light lies in a small part of it takes the table: where the mean of its factor's square over
        // the glowing surface is at least so many times its mean's square (a surface a quarter of which glows evenly:
        // 4). Below that the points by the area alone have about the same noise, and the table costs a quarter more
        // (the Light Textures scene: 14.3 s of CPU time for 11.2 s, its noise between two seeds 5.6 % for 5.2 %)
        static constexpr ASizeT MinContrast = 4;

        // Builds the table of the light's glowing parts by their images' brightness, for the light as it is placed and
        // sized now (after its images are set), if its images' contrast reaches the least (MinContrast); without it
        // the light's points spread by its form factor alone
        void spreadByImages(const LightInfo& light, Float minContrast = static_cast<Float>(MinContrast));

        // Whether the table is built: the light samples half of its points by it
        [[nodiscard]] bool spreadsByImages() const noexcept;

        // Whether the glowing surface is flat and glows from both of its sides (a rectangle both of whose faces
        // emit, a two-sided disc): its normals count either way
        [[nodiscard]] bool glowsFromBothSides() const noexcept;

        // The points for 8 values of two sample variables in [0, 1) by the table
        [[nodiscard]] Points samplePoints(const LightInfo& light, const Float8& xiX, const Float8& xiY) const noexcept;

        // The densities per area with which samplePoints gives points of the surface (relative to the light's
        // position), and the surface's outward unit normals there
        [[nodiscard]] Float8
        densitiesAt(const LightInfo& light, const Float3x8& fromCenter, Float3x8& normals) const noexcept;

        // The mean luminance of an image's values, each up to most: over the image, or over the disc in its square
        [[nodiscard]] static Float meanOf(const HDRImage& image, bool disc, Float most) noexcept;

        // The mean luminance over a box's face of its image as this surface shows it (turned by its rotation, black
        // where it doesn't cover the face), each value up to most
        [[nodiscard]] Float meanOnFace(const HDRImage& image) const noexcept;

    private:
        // Where points of the surface lie on it: their parts (a box's faces by LightInfo::faceIndex; a disc 0; a
        // tube's side 0, its caps at the axis's start 1 and end 2), which are their images' indices, their texture
        // coordinates within [0, 1], the outward normals and what the honeycomb lets pass towards the directions
        struct Places
        {
            Float8 parts;
            Float8 u;
            Float8 v;
            Float8 passed;
            Float3x8 normals;
            // the lanes that glow plainly whatever their part's image (a tube's caps), as bits
            UInt_32 plain;
            TextureWrap wrap;
            // whether the light has a surface to lie on (a box, a disc or a tube)
            bool known;
        };

        [[nodiscard]] Places
        placesOf(const LightInfo& light, const Float3x8& fromCenter, const Float3x8& towards, bool grid) const noexcept;

        // The falloff's factors by the cosines between the surface's normals and the directions the light leaves in
        [[nodiscard]] Float8 falloffAt(const Float8& cosines) const noexcept;

        // An image's value (not scaled) at a part's texture coordinates, through the rotation
        [[nodiscard]] Float4 valueAt(const HDRImage& image, Float u, Float v, TextureWrap wrap) const noexcept;

        const HDRImage* images[MaxImages];
        Float scales[MaxImages];
        Float bound;
        bool colored;

        // the rotation, its cosine and sine, and its share of a full turn
        Float rotation;
        Float rotationCosine;
        Float rotationSine;
        Float rotationTurns;

        // The table: per part where it begins in the parts' summed weight (one more, the last 1), its rows and
        // columns of cells and where its rows' starts (rows + 1 per part, the last 1), its cells' starts (columns + 1
        // per row) and its cells' densities per area (columns per row) begin; as floats, for the gathers
        static constexpr ASizeT TableParts = 8;
        Float partStarts[TableParts + 1];
        Float partRows[TableParts];
        Float partColumns[TableParts];
        Float rowOffsets[TableParts];
        Float cellOffsets[TableParts];
        Float densityOffsets[TableParts];
        std::vector<Float> rowStarts;
        std::vector<Float> cellStarts;
        std::vector<Float> cellDensities;
        ASizeT mostRows;
        ASizeT mostColumns;
        bool bothSides;
    };
}
