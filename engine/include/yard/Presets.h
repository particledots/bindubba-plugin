// The factory presets (the Preset menu). Plain C++.
//
// A preset sets the pattern: clocks, directions, jumps, reset, chance and seed, the 16 step pitches and lamps, Send, CV,
// Range, Note Length, Same Step, /1 Equals and Jump Rule. It never changes the player's own set-up: Key, Scale (both
// controls), Lowest Note, Velocity and Start.
// Entry 0 is Init (those controls at their defaults). Entries are only ever added at the END: the choice is saved with
// a project.

#pragma once

#include "yard/Engine.h"

namespace yard
{
namespace presets
{
    inline constexpr int kNumPresets = 13;

    inline const char* name (int i)
    {
        static const char* const names[kNumPresets] = {
            "Init",
            "Thirds Drift", "Jumping Sevens", "There and Back", "Backwards Rows", "Uneven Gait", "Holding Pattern",
            "Home Every Bar", "Loose Couplings", "Slow Shunting", "Sparse Signals", "Night Freight", "Drum Yard" };
        return i >= 0 && i < kNumPresets ? names[i] : "";
    }

    namespace detail
    {
        inline int ratio (double r)                 // index of a clock ratio
        {
            for (int i = 0; i < kNumRatios; ++i)
                if (kRatio4[i] == (int) (r * 4.0)) return i;
            return 0;
        }
        inline void pitches (Settings& s, const int (&p)[16]) { for (int i = 0; i < 16; ++i) s.pitch[i] = p[i]; }
        inline void rests (Settings& s, std::initializer_list<int> steps) { for (int n : steps) s.gate[n - 1] = false; }
    }

    // Are the settings a preset sets still as preset i set them? (The panel says "edited" when not.)
    inline bool matches (const Settings& s, int i);

    inline Settings get (int i)
    {
        using detail::ratio;
        constexpr int kHalf = 1, kQuarterNote = 3;                  // kLengthOfClock: 3/4 and 1/4 clock
        Settings s;
        switch (i)
        {
            case 1:                                                 // Thirds Drift: the rows turn against the columns
                s.clock[1] = ratio (3);
                detail::pitches (s, { 0, 35, 50, 60, 15, 50, 70, 85, 35, 60, 95, 75, 50, 70, 110, 120 });
                break;
            case 2:                                                 // Jumping Sevens: the README's example
                s.clock[1] = ratio (3); s.jump[0] = kJumpRatios + ratio (7);
                detail::pitches (s, { 0, 25, 35, 50, 60, 35, 85, 50, 25, 75, 60, 95, 35, 50, 15, 110 });
                break;
            case 3:                                                 // There and Back: forward, then back
                s.clock[1] = ratio (8); s.direction[0] = kDirectionRatios + ratio (8);
                detail::pitches (s, { 0, 25, 50, 60, 15, 35, 60, 85, 25, 50, 75, 95, 35, 60, 85, 120 });
                break;
            case 4:                                                 // Backwards Rows
                s.clock[1] = ratio (5); s.direction[0] = kReverse; s.length = kHalf; s.octaves = 3;
                detail::pitches (s, { 40, 0, 60, 25, 75, 50, 15, 95, 35, 85, 60, 110, 25, 70, 45, 120 });
                break;
            case 5:                                                 // Uneven Gait: 1.5 against 5
                s.clock[0] = ratio (1.5); s.clock[1] = ratio (5); s.jump[1] = kJumpRatios + ratio (16);
                detail::pitches (s, { 0, 50, 25, 60, 35, 0, 50, 25, 60, 35, 85, 50, 25, 60, 35, 95 });
                detail::rests (s, { 6, 11 });
                break;
            case 6:                                                 // Holding Pattern: a held jump
                s.clock[1] = ratio (2); s.jump[0] = kJumpRatios + ratio (8); s.jumpLength[0] = kJumpHold;
                detail::pitches (s, { 0, 15, 25, 35, 50, 60, 0, 75, 35, 0, 85, 60, 25, 95, 50, 110 });
                break;
            case 7:                                                 // Home Every Bar: Reset keeps a long pattern short
                s.clock[1] = ratio (3); s.reset = kJumpRatios + ratio (16);
                detail::pitches (s, { 0, 0, 60, 35, 0, 50, 35, 60, 25, 85, 0, 50, 60, 35, 95, 75 });
                detail::rests (s, { 2 });
                break;
            case 8:                                                 // Loose Couplings: clocks that miss
                s.chance[0] = 80; s.chance[1] = 50; s.seed = 7;
                detail::pitches (s, { 0, 35, 60, 25, 50, 85, 15, 70, 95, 40, 60, 25, 110, 50, 75, 35 });
                break;
            case 9:                                                 // Slow Shunting
                s.clock[0] = ratio (4); s.clock[1] = ratio (7); s.reset = kJumpRatios + ratio (128); s.octaves = 3;
                detail::pitches (s, { 0, 40, 60, 25, 75, 35, 0, 85, 50, 95, 40, 60, 110, 25, 75, 50 });
                break;
            case 10:                                                // Sparse Signals: short notes and many rests
                s.clock[1] = ratio (3.5); s.length = kQuarterNote; s.octaves = 4; s.sameStep = kRepeat;
                s.chance[1] = 75; s.seed = 23;
                detail::pitches (s, { 0, 95, 30, 60, 75, 45, 120, 15, 90, 60, 0, 105, 30, 75, 45, 60 });
                detail::rests (s, { 2, 4, 5, 7, 10, 12, 13, 15 });
                break;
            case 11:                                                // Night Freight: a low pulsing line
                s.base = 1; s.clock[1] = ratio (8); s.jump[1] = kJumpRatios + ratio (5); s.jumpRule = kJumpAsDescribed;
                s.length = kHalf; s.octaves = 1;
                detail::pitches (s, { 0, 0, 60, 0, 30, 0, 100, 60, 0, 0, 70, 100, 30, 60, 0, 120 });
                break;
            case 12:                                                // Drum Yard: Gates, a drum note for each step
                s.send = kSendGates; s.clock[1] = ratio (3); s.jump[0] = kJumpRatios + ratio (16); s.sameStep = kRepeat;
                s.length = kQuarterNote;
                detail::rests (s, { 4, 7, 12, 14 });
                break;
            default: break;
        }
        return s;
    }

    inline bool matches (const Settings& s, int i)
    {
        const Settings p = get (i);
        for (int a = 0; a < 2; ++a)
            if (s.clock[a] != p.clock[a] || s.direction[a] != p.direction[a] || s.jump[a] != p.jump[a]
                || s.jumpLength[a] != p.jumpLength[a] || s.chance[a] != p.chance[a])
                return false;
        for (int n = 0; n < 16; ++n)
            if (s.pitch[n] != p.pitch[n] || s.gate[n] != p.gate[n]) return false;
        return s.reset == p.reset && s.seed == p.seed && s.send == p.send && s.inverted == p.inverted && s.octaves == p.octaves
               && s.length == p.length && s.sameStep == p.sameStep && s.base == p.base && s.jumpRule == p.jumpRule;
    }
} // namespace presets
} // namespace yard
