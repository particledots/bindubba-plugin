// The 28 scales of the "Scale 28" control: the same list, in the same order and with the same names, as Bryn's other
// particledots plugins (copied from TONALATOR's engine/include/tonalator/Scales.h). Bit n = n semitones above the key.

#pragma once

namespace yard
{
    struct NamedScale { const char* name; int bits; };

    template <typename... N> constexpr int scaleBits (N... notes) { return ((1 << notes) | ...); }

    inline constexpr NamedScale kScales28[] = {
        { "Major (Ionian)",              scaleBits (0, 2, 4, 5, 7, 9, 11) },
        { "Dorian",                      scaleBits (0, 2, 3, 5, 7, 9, 10) },
        { "Phrygian",                    scaleBits (0, 1, 3, 5, 7, 8, 10) },
        { "Lydian",                      scaleBits (0, 2, 4, 6, 7, 9, 11) },
        { "Mixolydian",                  scaleBits (0, 2, 4, 5, 7, 9, 10) },
        { "Aeolian (Natural Minor)",     scaleBits (0, 2, 3, 5, 7, 8, 10) },
        { "Locrian",                     scaleBits (0, 1, 3, 5, 6, 8, 10) },
        { "Harmonic Minor",              scaleBits (0, 2, 3, 5, 7, 8, 11) },
        { "Melodic Minor",               scaleBits (0, 2, 3, 5, 7, 9, 11) },
        { "Harmonic Major",              scaleBits (0, 2, 4, 5, 7, 8, 11) },
        { "Hungarian Minor",             scaleBits (0, 2, 3, 6, 7, 8, 11) },
        { "Phrygian Dominant",           scaleBits (0, 1, 4, 5, 7, 8, 10) },
        { "Double Harmonic (Byzantine)", scaleBits (0, 1, 4, 5, 7, 8, 11) },
        { "Neapolitan Minor",            scaleBits (0, 1, 3, 5, 7, 8, 11) },
        { "Neapolitan Major",            scaleBits (0, 1, 3, 5, 7, 9, 11) },
        { "Enigmatic",                   scaleBits (0, 1, 4, 6, 8, 10, 11) },
        { "Major Pentatonic",            scaleBits (0, 2, 4, 7, 9) },
        { "Minor Pentatonic",            scaleBits (0, 3, 5, 7, 10) },
        { "Blues",                       scaleBits (0, 3, 5, 6, 7, 10) },
        { "Hirajoshi",                   scaleBits (0, 2, 3, 7, 8) },
        { "In Sen",                      scaleBits (0, 1, 5, 7, 10) },
        { "Kumoi",                       scaleBits (0, 2, 3, 7, 9) },
        { "Iwato",                       scaleBits (0, 1, 5, 6, 10) },
        { "Whole Tone",                  scaleBits (0, 2, 4, 6, 8, 10) },
        { "Octatonic (Whole-Half)",      scaleBits (0, 2, 3, 5, 6, 8, 9, 11) },
        { "Octatonic (Half-Whole)",      scaleBits (0, 1, 3, 4, 6, 7, 9, 10) },
        { "Prometheus",                  scaleBits (0, 2, 4, 6, 9, 10) },
        { "Chromatic",                   scaleBits (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11) },
    };
    inline constexpr int kNumScales28 = (int) (sizeof (kScales28) / sizeof (kScales28[0]));
    static_assert (kNumScales28 == 28, "28 scales");

    // The first build's 12 scales, as entries 1..28 of the list above.
    inline constexpr int kOldScaleIn28[12] = { 28, 1, 6, 8, 2, 3, 4, 5, 17, 18, 19, 24 };
} // namespace yard
