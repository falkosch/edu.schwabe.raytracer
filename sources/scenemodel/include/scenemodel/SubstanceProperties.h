#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // What a substance is to heat
    struct SubstanceProperties
    {
        // W / (m K), and J / (m^3 K): the density times the specific heat
        Float conductivity{};
        Float capacity{};

        // The share of a blackbody's heat radiation that it emits between 8 and 14 micrometres; a metal's polished
        Float emissivity{};

        // How thick things of it are as a rule, in millimetres: metal sheets, cups, leaves. 0: solid
        Float thickness{};
    };
}
