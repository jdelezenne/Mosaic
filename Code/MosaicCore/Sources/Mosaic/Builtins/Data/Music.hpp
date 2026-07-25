#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    struct Music
    {
        // Descriptive metadata; values may be empty if unknown
        String title;
        String artist;
        String album;
        String copyright;
        int numTracks = 0;
        int ppq = 0;            // pulses per quarter note (ticks per beat)
        double tempoBPM = 0.0;  // if a default tempo can be derived
    };
}
