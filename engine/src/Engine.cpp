// See include/yard/Engine.h and Grid.h.

#include "yard/Engine.h"

#include <algorithm>
#include <cmath>

namespace yard
{
    const char* const kScaleNames[kNumScales] = { "Chromatic", "Major", "Minor", "Harm. minor", "Dorian", "Phrygian",
                                                  "Lydian", "Mixolydian", "Major pent.", "Minor pent.", "Blues", "Whole tone" };
    // bit i = i semitones above the key
    static constexpr int kScaleBits[kNumScales] = {
        0b111111111111, 0b101010110101, 0b010110101101, 0b100110101101, 0b011010101101, 0b010110101011,
        0b101011010101, 0b011010110101, 0b001010010101, 0b010010101001, 0b010011101001, 0b010101010101 };

    static int clamp (int v, int lo, int hi) { return std::max (lo, std::min (hi, v)); }

    int stepNote (const Settings& s, int step)
    {
        step = clamp (step, 0, 15);
        if (s.send == kSendGates) return kFirstGateNote + step;
        const int span = clamp (s.octaves, 1, 5) * 12;
        int value = clamp (s.pitch[step], 0, kPitchMax);
        if (s.inverted) value = kPitchMax - value;                  // mirrored inside the range
        const int semis = (value * span + kPitchMax / 2) / kPitchMax;
        const int note = clamp (s.lowest + semis, 0, 127);
        const int bits = s.scale28 > 0 ? kScales28[clamp (s.scale28, 1, kNumScales28) - 1].bits
                                       : kScaleBits[clamp (s.scale, 0, kNumScales - 1)];
        for (int d = 0; d < 12; ++d)                                // the nearest note of the scale, the lower one if equal
            for (const int n : { note - d, note + d })
                if (n >= 0 && n <= 127 && (bits & (1 << ((n - s.key + 120) % 12))) != 0) return n;
        return note;
    }

    static int ratio (int index) { return kRatio4[clamp (index, 0, kNumRatios - 1)]; }

    bool chancePasses (const Settings& s, int axis, long long tick)
    {
        if (s.chance[axis] >= 100) return true;
        // a fixed mixing function (SplitMix64), so every Mac misses the same ticks
        std::uint64_t x = ((std::uint64_t) (unsigned) s.seed << 40) ^ ((std::uint64_t) axis << 36) ^ (std::uint64_t) tick;
        x += 0x9e3779b97f4a7c15ull;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
        x ^= x >> 31;
        return (int) (x % 100u) < s.chance[axis];
    }

    // What reaches the two counters at one moment.
    struct Moment
    {
        bool clock[2], reverse[2], jump[2], held[2], reset;
    };

    // The clocks first, then the jumps, horizontal first, then Reset. A held jump makes its counter ignore the clock.
    static bool apply (Grid& grid, const Moment& m, int rule)
    {
        const Grid before = grid;
        bool happened = false;
        for (int a = 0; a < 2; ++a)
        {
            if (m.clock[a] && ! m.held[a]) { grid.clock (a, m.reverse[a]); happened = true; }
            happened = happened || m.jump[a];
        }
        for (int a = 0; a < 2; ++a)
            if (m.jump[a] || m.held[a]) grid.jump (a, rule);
        if (m.reset) { grid = Grid(); happened = true; }
        return happened || ! (grid == before);
    }

    bool advance (Grid& grid, const Settings& s, long long tick, const bool buttonHeld[2])
    {
        Moment m;
        for (int a = 0; a < 2; ++a)
        {
            m.clock[a] = tick % ratio (s.clock[a]) == 0 && chancePasses (s, a, tick);
            m.reverse[a] = s.direction[a] == kReverse;
            if (s.direction[a] >= kDirectionRatios)
            {
                const int period = ratio (s.direction[a] - kDirectionRatios);
                m.reverse[a] = tick % period >= period / 2;
            }
            m.jump[a] = false;
            m.held[a] = buttonHeld != nullptr && buttonHeld[a] && s.jumpLength[a] == kJumpHold;
            if (s.jump[a] != kJumpOff)
            {
                const int period = ratio (s.jump[a] - kJumpRatios);
                const long long phase = tick % period;
                if (s.jumpLength[a] == kJumpHold) m.held[a] = m.held[a] || (tick >= period && phase < period / 2);
                else m.jump[a] = phase == 0;
            }
        }
        m.reset = s.reset != kJumpOff && tick % ratio (s.reset - kJumpRatios) == 0;
        return apply (grid, m, s.jumpRule);
    }

    // The same as calling advance() for 1, 2, 3 ... tick, but quick: it runs in the audio thread when Play is pressed or a
    // cycle comes round. Every ratio is an even number of ticks, so nothing can happen on an odd one, and the ratios are
    // counted along instead of divided out. engine_test compares the two.
    Grid positionAt (const Settings& s, long long tick)
    {
        // 107520 is a whole number of every ratio, so the clocks line up again there. Only a position many hours into a song
        // reaches this limit; it keeps the work bounded.
        constexpr long long limit = 107520LL * 20;
        Grid grid;
        if (tick <= 0) return grid;
        const int steps = (int) ((tick % limit) / 2);

        struct Counter
        {
            int period = 0, at = 0;                                 // in pairs of ticks
            bool wrapped = false;                                   // at least one whole period has gone by
            void move() { if (++at >= period) { at = 0; wrapped = true; } }
        } clock[2], direction[2], jump[2], reset;
        bool usesDirection[2], usesJump[2];
        const bool usesReset = s.reset != kJumpOff;
        if (usesReset) reset.period = ratio (s.reset - kJumpRatios) / 2;
        Moment m;
        for (int a = 0; a < 2; ++a)
        {
            clock[a].period = ratio (s.clock[a]) / 2;
            usesDirection[a] = s.direction[a] >= kDirectionRatios;
            usesJump[a] = s.jump[a] != kJumpOff;
            if (usesDirection[a]) direction[a].period = ratio (s.direction[a] - kDirectionRatios) / 2;
            if (usesJump[a]) jump[a].period = ratio (s.jump[a] - kJumpRatios) / 2;
            m.reverse[a] = s.direction[a] == kReverse;
            m.jump[a] = m.held[a] = false;
        }
        m.reset = false;
        for (int i = 0; i < steps; ++i)
        {
            for (int a = 0; a < 2; ++a)
            {
                clock[a].move();
                m.clock[a] = clock[a].at == 0 && chancePasses (s, a, (i + 1) * 2LL);
                if (usesDirection[a]) { direction[a].move(); m.reverse[a] = direction[a].at * 2 >= direction[a].period; }
                if (usesJump[a])
                {
                    jump[a].move();
                    if (s.jumpLength[a] == kJumpHold) m.held[a] = jump[a].wrapped && jump[a].at * 2 < jump[a].period;
                    else m.jump[a] = jump[a].at == 0;
                }
            }
            if (usesReset) { reset.move(); m.reset = reset.at == 0; }
            if (m.clock[0] || m.clock[1] || m.jump[0] || m.jump[1] || m.held[0] || m.held[1] || m.reset) apply (grid, m, s.jumpRule);
        }
        return grid;
    }

    // ------------------------------------------------------------------------------------------------

    int Engine::offsetOf (double time, const Segment& g)
    {
        const double o = (double) g.offset + (time - g.from) / g.qps;
        if (! (o > (double) g.offset)) return std::min (g.offset, g.last);
        if (o >= (double) g.last) return g.last;
        return std::min (g.last, (int) std::lround (o));
    }

    void Engine::endNote (int offset, Sink& out)
    {
        if (! voice.on) return;
        voice.on = false;
        out.note (offset, false, 1, voice.pitch, 0);
    }

    void Engine::flush (double upTo, const Segment& g, Sink& out)
    {
        if (voice.on && voice.off >= 0.0 && voice.off <= upTo)
            endNote (offsetOf (std::max (voice.off, g.from), g), out);
    }

    void Engine::bypass (Sink& out)
    {
        endNote (0, out);
        allOffPending = false;
        wasRunning = false;
        overshoot = -1.0;
    }

    // The grid has arrived at a step (or strikes it again).
    void Engine::playStep (const Settings& s, double time, const Segment& g, Sink& out)
    {
        const int step = grid.step();
        const double at = std::max (time, g.from);
        const int offset = offsetOf (at, g);
        endNote (offset, out);
        sounding = true;
        if (historySize < kHistory) steps[historySize++] = step;
        else
        {
            for (int i = 1; i < kHistory; ++i) steps[i - 1] = steps[i];
            steps[kHistory - 1] = step;
        }
        if (! s.gate[step]) return;
        voice.on = true;
        voice.pitch = stepNote (s, step);
        const int length = clamp (s.length, 0, kNumLengths - 1);
        voice.off = length == 0 ? -1.0 : at + kLengthOfClock[length] * kBaseQuarters[base];
        out.note (offset, true, 1, voice.pitch, clamp (s.velocity, 1, 127));
    }

    // Everything up to and including `ppq` has happened, except that the step there has not sounded yet.
    void Engine::begin (const Settings& s, double ppq)
    {
        base = clamp (s.base, 0, kNumBases - 1);
        const double clock = kBaseQuarters[base], quarter = clock / 4.0;
        // Restart keeps the clocks on the song's own /1 grid. Before bar 1 (a count-in) both wait for bar 1.
        origin = s.start == kRestart && ppq > 0.0 ? std::floor ((ppq + kStartTolerance) / clock) * clock : 0.0;
        lastTick = (long long) std::floor ((ppq + kStartTolerance - origin) / quarter);
        grid = s.start == kRestart ? Grid() : positionAt (s, std::max (0LL, lastTick));
        sounding = false;
    }

    void Engine::render (const Settings& s, const bool held[2], const Segment& g, Sink& out)
    {
        const double quarter = kBaseQuarters[base] / 4.0;
        if (! sounding && lastTick >= 0) playStep (s, g.from, g, out);      // Play, a jump or a cycle landed here
        for (int guard = 0; guard < 1000000; ++guard)
        {
            const long long n = lastTick + 1;
            const double t = origin + (double) n * quarter;
            if (! (t < g.to - 1.0e-9)) break;
            flush (t, g, out);
            lastTick = n;
            if (n < 0) continue;                                            // a count-in before bar 1
            if (n == 0) { playStep (s, t, g, out); continue; }
            const int before = grid.step();
            const bool happened = advance (grid, s, n, held);
            if (grid.step() != before || (happened && s.sameStep == kRepeat)) playStep (s, t, g, out);
        }
        flush (g.to - 1.0e-9, g, out);                                      // a note that ends inside this stretch
    }

    void Engine::process (const Settings& s, const Block& b, Sink& out)
    {
        const bool run = b.playing && b.havePosition && b.sampleRate > 0.0 && std::isfinite (b.ppq) && std::fabs (b.ppq) < 1.0e8;
        if (b.numSamples <= 0) return;                                      // nowhere to put a note: wait for a real block

        if (allOffPending) { endNote (0, out); allOffPending = false; }
        if (! run)
        {
            endNote (0, out);
            wasRunning = false;
            sounding = false;
            overshoot = -1.0;
            return;
        }

        const double bpm = std::isfinite (b.bpm) && b.bpm > 0.0 ? std::min (b.bpm, 1000.0) : 120.0;
        const double qps = bpm / 60.0 / b.sampleRate;
        const double p0 = b.ppq, p1 = p0 + b.numSamples * qps;
        const bool loop = b.looping && std::isfinite (b.loopStart) && std::isfinite (b.loopEnd)
                          && b.loopEnd > b.loopStart + kJumpTolerance;

        bool restart = ! wasRunning, cycled = false;
        double from = p0;
        if (wasRunning && std::fabs (p0 - expected) > kJumpTolerance + std::fabs (qps - previousQps) * previousSamples)
        {
            const bool alreadyRound = loop && overshoot >= 0.0 && p0 >= b.loopStart - kJumpTolerance
                                      && p0 <= b.loopStart + overshoot + kJumpTolerance;
            if (! alreadyRound)                                             // the playhead jumped, or a cycle came round
            {
                restart = true;
                cycled = loop && std::fabs (p0 - b.loopStart) <= kJumpTolerance;
                if (cycled) from = std::min (p0, b.loopStart);
            }
        }
        if (restart)
        {
            endNote (0, out);
            begin (s, from);
            if (! cycled) historySize = 0;
        }
        else if (base != clamp (s.base, 0, kNumBases - 1))                  // /1 now equals something else
        {
            const int before = grid.step();
            if (s.start == kFollowSong)
            {
                const bool was = sounding;
                begin (s, p0);
                sounding = was && grid.step() == before;                    // sounds again only if it lands elsewhere
            }
            else
            {
                base = clamp (s.base, 0, kNumBases - 1);
                lastTick = (long long) std::floor ((p0 + kStartTolerance - origin) / (kBaseQuarters[base] / 4.0));
            }
        }
        wasRunning = true;
        previousQps = qps;
        previousSamples = b.numSamples;

        const int last = b.numSamples - 1;
        Segment g { p0, p1, qps, 0, last };

        if (sounding)                                                       // Jump Now and Reset Now act at once
        {
            const Grid before = grid;
            bool pressed = false;
            for (int a = 0; a < 2; ++a)
                if (b.jumpPressed[a]) { grid.jump (a, s.jumpRule); pressed = true; }
            if (b.resetPressed) { grid = Grid(); pressed = true; }
            if (grid.step() != before.step() || (pressed && s.sameStep == kRepeat)) playStep (s, p0, g, out);
        }

        bool wrapped = false;
        // A block that runs over the cycle end continues from the cycle start (several times for a tiny cycle).
        for (int turns = 0; loop && turns < 64 && g.from < b.loopEnd - 1.0e-9 && g.to > b.loopEnd + 1.0e-9; ++turns)
        {
            const double over = g.to - b.loopEnd;
            Segment before = g;
            before.to = b.loopEnd;
            render (s, b.jumpHeld, before, out);
            const int at = offsetOf (b.loopEnd, g);
            endNote (at, out);
            begin (s, b.loopStart);
            g = { b.loopStart, b.loopStart + over, qps, at, last };
            wrapped = true;
        }
        render (s, b.jumpHeld, g, out);
        expected = g.to;
        overshoot = wrapped ? g.to - b.loopStart : -1.0;
    }
} // namespace yard
