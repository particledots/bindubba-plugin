// Self-tests of the SWITCHYARD engine. The build workflow runs them on every push.
//   1. The grid against a bit-by-bit model of the two CD4029 counters, wired as traced on the circuit board.
//   2. Known step orders, including the published Bindubba 3 example. Printed, so nobody has to count steps by ear.
//   3. Tick times of all 15 ratios.
//   4. Follow song: any start point, block size and sample rate gives the same steps. Restart.
//   5. Pitches: scales, range, inverted, gates. Note lengths, tie and repeat.
//   6. Jump Now, held jumps, directions from a ratio.
//   7. Stop, jumps, cycles, count-in, and a stuck-note fuzz.
//   8. Added in 0.2.0: with the new controls at their defaults it plays exactly as 0.1.0 did; the 28 scales; Reset;
//      Clock Chance; the presets.

#include "yard/Engine.h"
#include "yard/Presets.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "same_as_0_1_0.h"

using namespace yard;

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                                   \
    do { ++checks;                                                         \
         if (! (cond)) { ++failures;                                       \
             if (failures < 30) { std::printf ("FAIL line %d: %s   ", __LINE__, #cond); std::printf (__VA_ARGS__); std::printf ("\n"); } } \
    } while (0)

struct Event { long long sample; bool on; int pitch, velocity; };

struct Host final : Sink
{
    Engine engine;
    Block b;
    std::vector<Event> events;
    std::vector<int> visited;                       // steps as numbered on the panel, one per note-on in Gates mode
    long long clock = 0;
    int held = 0;
    Host() { b.havePosition = true; }
    void note (int offset, bool on, int channel, int pitch, int velocity) override
    {
        CHECK (offset >= 0 && offset < std::max (1, b.numSamples), "offset %d of %d", offset, b.numSamples);
        CHECK (channel == 1 && pitch >= 0 && pitch <= 127, "channel %d pitch %d", channel, pitch);
        held += on ? 1 : -1;
        CHECK (held == 0 || held == 1, "%d notes held", held);
        if (! events.empty()) CHECK (events.back().sample <= clock + offset, "events in order");
        events.push_back ({ clock + offset, on, pitch, velocity });
        if (on) visited.push_back (pitch - kFirstGateNote + 1);
    }
    void run (const Settings& s, int n)
    {
        b.numSamples = n;
        engine.process (s, b, *this);
        b.jumpPressed[0] = b.jumpPressed[1] = b.resetPressed = false;
        clock += n;
        if (b.playing && n > 0)
        {
            b.ppq += n * b.bpm / 60.0 / b.sampleRate;
            if (b.looping && b.ppq >= b.loopEnd - 1.0e-9) b.ppq = b.loopStart + std::max (0.0, b.ppq - b.loopEnd);
        }
    }
    void play (const Settings& s, double quarters, int block = 512)
    {
        b.playing = true;
        long long left = (long long) std::llround (quarters * 60.0 / b.bpm * b.sampleRate);
        while (left > 0) { const int n = (int) std::min<long long> (left, block); run (s, n); left -= n; }
    }
};

static Settings gates() { Settings s; s.send = kSendGates; return s; }
static int ratioIndex (const char* name) { for (int i = 0; i < kNumRatios; ++i) if (std::string (name) == kRatioNames[i]) return i; std::abort(); }

static const std::string kChancePin = "0001011011010010010001100000010111100000110011111011100110011001";

static std::string list (const std::vector<int>& v) { std::string s; for (int x : v) s += std::to_string (x) + " "; return s; }

// ------------------------------------------------------------------------------------------------ 1. the chips

// Each preset input is wired as traced on the board; every pass all loading bits copy their inputs at once, until quiet.
struct Chips
{
    int q[2][4] = {};
    void clock (int a, bool down)
    {
        int n = q[a][0] | q[a][1] << 1 | q[a][2] << 2 | q[a][3] << 3;
        n = (n + (down ? 15 : 1)) & 15;
        for (int i = 0; i < 4; ++i) q[a][i] = n >> i & 1;
    }
    void preset (int a)
    {
        for (int pass = 0; pass < 8; ++pass)
        {
            const int o = 1 - a;
            const int in[4] = { q[a][3], q[a][2], q[o][0], q[o][1] };
            for (int i = 0; i < 4; ++i) q[a][i] = in[i];
        }
    }
    int count (int a) const { return q[a][0] | q[a][1] << 1 | q[a][2] << 2 | q[a][3] << 3; }
};

static void testChips()
{
    std::mt19937 rng (1);
    std::set<int> landings;
    for (int run = 0; run < 2000; ++run)
    {
        Chips c; Grid g;
        for (int i = 0; i < 200; ++i)
        {
            const int what = (int) (rng() % 6), axis = what & 1;
            if (what < 4) { c.clock (axis, what >= 2); g.clock (axis, what >= 2); }
            else { c.preset (axis); g.jump (axis, kJumpAsWired); landings.insert (g.step() + 1); }
            CHECK (c.count (0) == g.count[0] && c.count (1) == g.count[1], "chips %d %d, grid %d %d", c.count (0), c.count (1), g.count[0], g.count[1]);
        }
    }
    CHECK (landings == (std::set<int> { 1, 7, 10, 16 }), "a jump as wired lands on %zu steps", landings.size());

    // As described: the position comes from the other counter's 3rd and 4th bits, and can be any step
    landings.clear();
    for (int h = 0; h < 16; ++h) for (int v = 0; v < 16; ++v)
    {
        Grid g; g.count[0] = h; g.count[1] = v;
        g.jump (kHorizontal, kJumpAsDescribed);
        CHECK (g.column() == v >> 2 && g.count[1] == v, "as described");
        landings.insert (g.step());
    }
    CHECK (landings.size() == 16, "as described reaches every step");
}

// ------------------------------------------------------------------------------------------------ 2. step orders

static std::vector<int> order (const Settings& s, int clocks)
{
    std::vector<int> v { 1 };
    for (int c = 1; c <= clocks; ++c) v.push_back (positionAt (s, c * 4).step() + 1);
    return v;
}

static void expect (const char* what, const std::vector<int>& got, const std::vector<int>& want)
{
    std::printf ("%-46s %s\n", what, list (got).c_str());
    CHECK (got == want, "%s: wanted %s", what, list (want).c_str());
}

static void testOrders()
{
    Settings s;
    expect ("H /1, V /4", order (s, 16), { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 1 });
    s.direction[0] = kReverse;
    expect ("H /1 reverse, V /4", order (s, 8), { 1, 4, 3, 2, 5, 8, 7, 6, 9 });
    s = Settings(); s.clock[1] = ratioIndex ("/3");
    expect ("H /1, V /3", order (s, 16), { 1, 2, 3, 8, 5, 6, 11, 12, 9, 14, 15, 16, 1, 2, 3, 8, 5 });
    s.jump[0] = kJumpRatios + ratioIndex ("/7");
    expect ("H /1, V /3, H jump /7, as wired", order (s, 24),
            { 1, 2, 3, 8, 5, 6, 11, 10, 11, 16, 13, 14, 3, 4, 1, 6, 7, 8, 9, 10, 11, 16, 13, 14, 3 });
    s.jumpRule = kJumpAsDescribed;
    expect ("the same, as described", order (s, 24),
            { 1, 2, 3, 8, 5, 6, 11, 9, 10, 15, 16, 13, 2, 3, 2, 7, 8, 5, 10, 11, 12, 14, 15, 16, 1 });

    // The published Bindubba 3 example, "v" = a vertical clock together with a horizontal one
    Grid g;
    std::vector<int> got { 1 };
    for (const char* c : { "h", "hv", "h", "hv", "h", "h", "hv", "h", "h", "hv", "h" })
    {
        g.clock (kHorizontal, false);
        if (c[1] == 'v') g.clock (kVertical, false);
        got.push_back (g.step() + 1);
    }
    expect ("published Bindubba 3 example", got, { 1, 2, 7, 8, 9, 10, 11, 16, 13, 14, 3, 4 });

    // Forward for half of /8, back for half: 4 is the turning point
    s = Settings(); s.clock[1] = ratioIndex ("/256"); s.direction[0] = kDirectionRatios + ratioIndex ("/8");
    expect ("H /1 with direction /8", order (s, 16), { 1, 2, 3, 4, 3, 2, 1, 4, 1, 2, 3, 4, 3, 2, 1, 4, 1 });
}

// ------------------------------------------------------------------------------------------------ 3. ratios

static void testRatios()
{
    const double values[kNumRatios] = { 1, 1.5, 2, 2.5, 3, 3.5, 4, 5, 7, 8, 16, 32, 64, 128, 256 };
    for (int i = 0; i < kNumRatios; ++i)
    {
        CHECK (std::fabs (kRatio4[i] / 4.0 - values[i]) < 1e-9, "ratio %d", i);
        CHECK (std::fabs (std::atof (kRatioNames[i] + 1) - values[i]) < 1e-9, "name %s", kRatioNames[i]);
        for (int base = 0; base < kNumBases; ++base)
        {
            Settings s = gates(); s.clock[0] = i; s.clock[1] = i; s.direction[1] = kReverse; s.base = base;
            Host h; h.b.bpm = 137.0;
            const double period = values[i] * kBaseQuarters[base];
            h.play (s, period * 5.5, 4096);
            std::vector<long long> ons;
            for (auto& e : h.events) if (e.on) ons.push_back (e.sample);
            CHECK (ons.size() == 6, "%s: %zu steps", kRatioNames[i], ons.size());
            for (size_t k = 0; k < ons.size(); ++k)
                CHECK (std::fabs ((double) ons[k] - (double) k * period * 60.0 / 137.0 * 48000.0) <= 1.0, "%s step %zu", kRatioNames[i], k);
        }
    }
    CHECK (107520 % 1024 == 0 && 107520 % (4 * 3) == 0 && 107520 % 6 == 0 && 107520 % 10 == 0 && 107520 % 14 == 0
           && 107520 % 20 == 0 && 107520 % 28 == 0, "the clocks line up");
}

// ------------------------------------------------------------------------------------------------ 4. where it starts

static Settings randomSettings (std::mt19937& rng)
{
    auto pick = [&rng] (int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
    Settings s;
    for (int a = 0; a < 2; ++a)
    {
        s.clock[a] = pick (0, 9); s.direction[a] = pick (0, 11); s.jump[a] = pick (0, 10); s.jumpLength[a] = pick (0, 1);
    }
    for (int i = 0; i < 16; ++i) { s.pitch[i] = pick (0, 120); s.gate[i] = pick (0, 3) != 0; }
    s.send = pick (0, 1); s.inverted = pick (0, 1) != 0; s.lowest = pick (12, 84); s.octaves = pick (1, 5); s.key = pick (0, 11);
    s.scale = pick (0, kNumScales - 1); s.length = pick (0, 4); s.velocity = pick (1, 127); s.sameStep = pick (0, 1);
    s.base = pick (0, 3); s.start = pick (0, 1); s.jumpRule = pick (0, 1);
    s.scale28 = pick (0, 1) == 0 ? 0 : pick (1, kNumScales28);
    s.reset = pick (0, 2) == 0 ? pick (1, 11) : 0;
    for (int a = 0; a < 2; ++a) s.chance[a] = pick (0, 1) == 0 ? 100 : pick (0, 100);
    s.seed = pick (1, 999);
    return s;
}

static void testStarts()
{
    std::mt19937 rng (7);
    for (int run = 0; run < 300; ++run)
    {
        Settings s = randomSettings (rng);
        s.start = kFollowSong;
        const double clock = kBaseQuarters[s.base];
        Host whole;
        whole.play (s, 40 * clock, 512);
        // from a point in the song: every note that begins after it is the same
        const int startClock = 1 + (int) (rng() % 20);
        Host part;
        part.b.ppq = startClock * clock;
        part.play (s, (40 - startClock) * clock, 1 + (int) (rng() % 3000));
        const double perClock = clock * 24000.0;
        std::vector<std::pair<long long, int>> a, b;
        for (auto& e : whole.events) if (e.on && (double) e.sample > startClock * perClock + 2 && (double) e.sample < 39.9 * perClock) a.push_back ({ e.sample, e.pitch });
        for (auto& e : part.events)  if (e.on && e.sample > 2 && (double) e.sample + startClock * perClock < 39.9 * perClock) b.push_back ({ e.sample + (long long) (startClock * perClock), e.pitch });
        bool same = a.size() == b.size();
        for (size_t i = 0; same && i < a.size(); ++i) same = a[i].second == b[i].second && std::llabs (a[i].first - b[i].first) <= 1;
        CHECK (same, "run %d: from clock %d, %zu and %zu notes", run, startClock, a.size(), b.size());
        CHECK (whole.engine.currentStep() == part.engine.currentStep(), "run %d ends on the same step", run);
    }

    // block sizes and sample rates
    for (int run = 0; run < 60; ++run)
    {
        const Settings s = randomSettings (rng);
        std::vector<std::vector<Event>> all;
        for (int block : { 32, 441, 4096 }) { Host h; h.b.bpm = 93.0; h.play (s, 24, block); all.push_back (h.events); }
        for (auto& v : all)
        {
            bool same = v.size() == all[0].size();
            for (size_t i = 0; same && i < v.size(); ++i) same = v[i].on == all[0][i].on && v[i].pitch == all[0][i].pitch && std::llabs (v[i].sample - all[0][i].sample) <= 1;
            CHECK (same, "run %d: block size changes the notes (%zu, %zu)", run, v.size(), all[0].size());
        }
        Host other; other.b.bpm = 93.0; other.b.sampleRate = 96000.0; other.play (s, 24, 512);
        CHECK (other.events.size() == all[0].size(), "run %d: sample rate changes the notes", run);
    }

    // Restart: step 1 wherever Play begins, clocks on the song's /1 grid
    Settings s = gates(); s.start = kRestart;
    for (double start : { 0.0, 1.0, 5.25, 7.1, -2.0 })
    {
        Host h; h.b.ppq = start;
        h.play (s, 1.4 + std::max (0.0, -start), 100);
        CHECK (h.visited.size() >= 5 && h.visited[0] == 1 && h.visited[1] == 2 && h.visited[2] == 3, "restart from %.2f: %s", start, list (h.visited).c_str());
        long long second = 0; int n = 0;
        for (auto& e : h.events) if (e.on && ++n == 2) second = e.sample;
        const double at = (start + (double) second / 24000.0) / 0.25;
        CHECK (std::fabs (at - std::round (at)) < 0.001, "restart from %.2f: the second step is on the grid", start);
    }
    // count-in: nothing before bar 1
    for (int start : { kFollowSong, kRestart })
    {
        Host h; s.start = start; h.b.ppq = -4.0;
        h.play (s, 3.99);
        CHECK (h.events.empty() && ! h.engine.started(), "silent during a count-in");
        h.play (s, 0.5);
        CHECK (! h.events.empty() && std::llabs (h.events[0].sample - 96000) <= 1 && h.visited[0] == 1, "step 1 at bar 1");
    }

    // the quick way to a position against one tick at a time
    for (int run = 0; run < 400; ++run)
    {
        Settings t = randomSettings (rng);
        for (int a = 0; a < 2; ++a)
        {
            t.clock[a] = (int) (rng() % 15); t.direction[a] = (int) (rng() % 17); t.jump[a] = (int) (rng() % 16);
        }
        t.reset = run % 2 == 0 ? (int) (rng() % 16) : 0;
        Grid slowly;
        for (long long n = 1; n <= 3000; ++n)
        {
            advance (slowly, t, n, nullptr);
            if (n % 97 == 0 || n < 40) CHECK (positionAt (t, n) == slowly, "run %d: position at %lld", run, n);
        }
    }

    // how long working out a far position takes
    Settings slow = randomSettings (rng);
    slow.base = 3;
    const auto t0 = std::chrono::steady_clock::now();
    int sum = 0;
    for (int i = 0; i < 200; ++i) sum += positionAt (slow, 1200 * 32 + i).step();    // ten minutes at 120 bpm, /1 = 1/32
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / 200.0;
    std::printf ("::notice title=engine speed::working out the position 10 minutes into a song takes %.2f ms (%d)\n", ms, sum);
    CHECK (ms < 3.0, "%.2f ms", ms);
}

// ------------------------------------------------------------------------------------------------ 5. notes

static void testNotes()
{
    const std::vector<int> scales[kNumScales] = {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 },
        { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 }, { 0, 2, 4, 5, 7, 9, 10 },
        { 0, 2, 4, 7, 9 }, { 0, 3, 5, 7, 10 }, { 0, 3, 5, 6, 7, 10 }, { 0, 2, 4, 6, 8, 10 } };
    Settings s;
    for (int scale = 0; scale < kNumScales; ++scale)
        for (int key = 0; key < 12; ++key)
        {
            s.scale = scale; s.key = key;
            std::set<int> found;
            for (int v = 0; v <= kPitchMax; ++v)
                for (int lowest : { 12, 45, 84 })
                {
                    s.pitch[0] = v; s.lowest = lowest; s.octaves = 5;
                    const int n = stepNote (s, 0), raw = std::min (127, lowest + v / 2 + (v & 1));
                    found.insert ((n - key + 120) % 12);
                    CHECK (n >= 0 && n <= 127 && std::abs (n - raw) <= 3, "note %d for %d", n, raw);
                }
            CHECK (std::vector<int> (found.begin(), found.end()) == scales[scale], "scale %s in key %d", kScaleNames[scale], key);
        }
    s = Settings();
    const int wanted[16] = { 45, 48, 52, 50, 55, 52, 57, 60, 50, 55, 48, 64, 57, 62, 67, 52 };     // the approved draft's notes
    for (int i = 0; i < 16; ++i) CHECK (stepNote (s, i) == wanted[i], "step %d is %d", i + 1, stepNote (s, i));
    s.scale = 0; s.pitch[0] = 0; s.inverted = true;
    CHECK (stepNote (s, 0) == 69, "inverted: the lowest becomes the highest");
    s.pitch[0] = 60;
    CHECK (stepNote (s, 0) == 57, "inverted: the middle stays");
    s.send = kSendGates;
    CHECK (stepNote (s, 0) == 36 && stepNote (s, 15) == 51, "gates C1 to D#2");

    // lengths: the whole step, or a part of a /1 clock
    for (int length = 0; length < kNumLengths; ++length)
    {
        Settings t = gates(); t.length = length;
        Host h; h.play (t, 4.0);
        for (size_t i = 0; i + 1 < h.events.size(); i += 2)
        {
            const double want = length == 0 ? 6000.0 : 6000.0 * kLengthOfClock[length];
            CHECK (h.events[i].on && ! h.events[i + 1].on && std::fabs ((double) (h.events[i + 1].sample - h.events[i].sample) - want) <= 1.0,
                   "length %d: %lld", length, h.events[i + 1].sample - h.events[i].sample);
        }
    }
    // silent steps rest
    Settings t = gates(); t.gate[3] = false; t.gate[4] = false;
    Host h; h.play (t, 1.7);
    CHECK (h.visited == (std::vector<int> { 1, 2, 3, 6, 7 }), "%s", list (h.visited).c_str());
    CHECK (h.events[5].sample == 18000 && ! h.events[5].on, "step 3 ends where the silent step begins");

    // jumping on the spot: with hardly any clocks, a jump on step 1 lands on step 1
    Settings r = gates(); r.clock[0] = ratioIndex ("/256"); r.clock[1] = ratioIndex ("/256"); r.jump[0] = kJumpRatios + ratioIndex ("/2");
    Host tie; tie.play (r, 4.0);
    CHECK (tie.visited == (std::vector<int> { 1 }), "tie: %s", list (tie.visited).c_str());
    r.sameStep = kRepeat;
    Host rep; rep.play (r, 3.99);
    CHECK (rep.visited == (std::vector<int> (8, 1)), "repeat: %s", list (rep.visited).c_str());
}

// ------------------------------------------------------------------------------------------------ 6. jumps and directions

static void testJumps()
{
    // Held jump from a ratio: high for the first half of each /8, so H stops counting and follows V
    Settings s = gates(); s.clock[1] = ratioIndex ("/2"); s.jump[0] = kJumpRatios + ratioIndex ("/8"); s.jumpLength[0] = kJumpHold;
    for (int c = 8; c < 40; ++c)
    {
        const Grid g = positionAt (s, c * 4);
        if (c % 8 < 4) CHECK (g.column() == swapBits (g.row()), "clock %d: held, column follows row", c);
    }
    const auto v = order (s, 16);
    std::printf ("%-46s %s\n", "H /1, V /2, H jump /8 held", list (v).c_str());
    CHECK (v[12] != v[13], "counting again after the hold");

    // Jump Now
    for (int rule = 0; rule < 2; ++rule)
    {
        Settings t = gates(); t.jumpRule = rule;
        Host h; h.play (t, 1.3);                                    // step 6 (column 2, row 2)
        CHECK (h.visited.back() == 6, "%s", list (h.visited).c_str());
        h.b.jumpPressed[0] = true;
        h.run (t, 64);
        CHECK (h.visited.back() == (rule == 0 ? 7 : 5), "Jump Now, rule %d: step %d", rule, h.visited.back());
        h.play (t, 0.2, 64);
        CHECK (h.visited.back() == (rule == 0 ? 8 : 6), "and on from there: %d", h.visited.back());
    }
    // Jump Now held with Hold: the axis stays put and follows
    Settings t = gates(); t.jumpLength[0] = kJumpHold;
    Host h; h.play (t, 0.3);
    h.b.jumpPressed[0] = true; h.b.jumpHeld[0] = true;
    h.play (t, 4.0, 256);
    std::vector<int> tail (h.visited.end() - 4, h.visited.end());
    CHECK (tail == (std::vector<int> { 7, 10, 16, 1 }), "held: %s", list (tail).c_str());
    // both at once: the row decides
    Host both; Settings u = gates(); both.play (u, 1.3);
    both.b.jumpPressed[0] = both.b.jumpPressed[1] = true;
    both.run (u, 64);
    CHECK (both.visited.back() == 7, "both: %d", both.visited.back());
}

// ------------------------------------------------------------------------------------------------ 7. transport

static void testTransport()
{
    std::mt19937 rng (99);
    // a cycle plays the same steps every time round, for either kind of start
    for (int run = 0; run < 80; ++run)
    {
        Settings s = randomSettings (rng);
        Host h; h.b.looping = true; h.b.loopStart = 4.0; h.b.loopEnd = 8.0; h.b.ppq = 4.0;
        const int block = 1 + (int) (rng() % 5000);
        const long long loop = 96000;
        h.play (s, 16.0, block);
        std::map<long long, std::vector<std::pair<long long, int>>> passes;
        for (auto& e : h.events) if (e.on) { const long long p = (e.sample + 2) / loop; passes[p].push_back ({ e.sample - p * loop, e.pitch }); }
        for (int p = 1; p < 4; ++p)
        {
            bool same = passes[p].size() == passes[0].size();
            for (size_t i = 0; same && i < passes[0].size(); ++i) same = passes[p][i].second == passes[0][i].second && std::llabs (passes[p][i].first - passes[0][i].first) <= 2;
            CHECK (same, "run %d pass %d: %zu notes, first pass %zu", run, p, passes[p].size(), passes[0].size());
        }
    }
    // everything ends on stop, bypass, reset, All Notes Off
    for (int way = 0; way < 4; ++way)
    {
        Host h; Settings s = gates(); h.play (s, 0.3);
        CHECK (h.held == 1, "sounding");
        if (way == 0) { h.b.playing = false; h.run (s, 64); }
        if (way == 1) h.engine.bypass (h);
        if (way == 2) { h.engine.reset(); const size_t n = h.events.size(); h.run (s, 64); CHECK (h.events.size() > n && ! h.events[n].on, "reset ends the note"); }
        if (way == 3) h.engine.allNotesOff (h);
        if (way != 2) CHECK (h.held == 0, "way %d", way);
    }
    // changing what /1 equals while playing keeps going
    for (int start : { kFollowSong, kRestart })
    {
        Host h; Settings s = gates(); s.start = start;
        h.play (s, 3.1); s.base = 3; h.play (s, 3.0); s.base = 0; h.play (s, 6.0);
        CHECK (h.held == 1 && h.visited.size() > 30, "%zu", h.visited.size());
        if (start == kFollowSong) CHECK (h.engine.currentStep() == positionAt (s, (long long) std::floor (h.b.ppq * 4.0)).step(), "follows the song");
    }
    // fuzz
    long long notes = 0; int blocks = 0;
    for (int run = 0; run < 150; ++run)
    {
        Host h; Settings s = randomSettings (rng);
        auto pick = [&rng] (int lo, int hi) { return lo + (int) (rng() % (unsigned) (hi - lo + 1)); };
        h.b.playing = true;
        for (int i = 0; i < 600; ++i, ++blocks)
        {
            if (pick (0, 9) == 0) s = randomSettings (rng);
            if (pick (0, 40) == 0) h.b.playing = ! h.b.playing;
            if (pick (0, 40) == 0) h.b.ppq = pick (-16, 400) * 0.25 + pick (0, 100) * 0.001;
            if (pick (0, 40) == 0) h.b.bpm = pick (20, 990);
            if (pick (0, 40) == 0) { h.b.looping = ! h.b.looping; h.b.loopStart = pick (0, 16) * 0.5; h.b.loopEnd = h.b.loopStart + pick (0, 16) * 0.25; }
            if (pick (0, 200) == 0) h.engine.reset();
            if (pick (0, 200) == 0) h.engine.bypass (h);
            for (int a = 0; a < 2; ++a) { h.b.jumpPressed[a] = pick (0, 10) == 0; h.b.jumpHeld[a] = pick (0, 5) == 0; }
            h.b.resetPressed = pick (0, 15) == 0;
            h.run (s, pick (0, 20) == 0 ? pick (0, 2) : pick (1, 4096));
        }
        h.b.playing = false; h.run (s, 64);
        CHECK (h.held == 0, "run %d: a note is stuck", run);
        notes += (long long) h.visited.size();
    }
    CHECK (notes > 20000, "the fuzz played %lld notes", notes);
    std::printf ("stuck-note fuzz: %d blocks, %lld notes, none stuck\n", blocks, notes);
    // nonsense from a host
    Host h; Settings s;
    for (double bad : { std::nan (""), std::numeric_limits<double>::infinity(), 1.0e12, -1.0e12 }) { h.b.playing = true; h.b.ppq = bad; h.b.numSamples = 64; h.engine.process (s, h.b, h); CHECK (h.held == 0, "silent"); }
    h.b.ppq = 9.0e7; h.b.numSamples = 512; h.engine.process (s, h.b, h);
}

// ------------------------------------------------------------------------------------------------ 8. added in 0.2.0

static void testSameAsBefore()
{
    int same = 0;
    for (int i = 0; i < same010::kRuns; ++i)
    {
        const bool ok = same010::run (i) == kSame010[i];
        same += ok ? 1 : 0;
        CHECK (ok, "setting %d plays differently from 0.1.0", i);
    }
    std::printf ("::notice title=engine 0.1.0::%d of %d settings play exactly as 0.1.0 did\n", same, same010::kRuns);
}

static void testScales28()
{
    // written out a second time, from the usual definitions
    const std::vector<int> want[28] = {
        { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,9,10 }, { 0,1,3,5,7,8,10 }, { 0,2,4,6,7,9,11 }, { 0,2,4,5,7,9,10 }, { 0,2,3,5,7,8,10 },
        { 0,1,3,5,6,8,10 }, { 0,2,3,5,7,8,11 }, { 0,2,3,5,7,9,11 }, { 0,2,4,5,7,8,11 }, { 0,2,3,6,7,8,11 }, { 0,1,4,5,7,8,10 },
        { 0,1,4,5,7,8,11 }, { 0,1,3,5,7,8,11 }, { 0,1,3,5,7,9,11 }, { 0,1,4,6,8,10,11 }, { 0,2,4,7,9 }, { 0,3,5,7,10 },
        { 0,3,5,6,7,10 }, { 0,2,3,7,8 }, { 0,1,5,7,10 }, { 0,2,3,7,9 }, { 0,1,5,6,10 }, { 0,2,4,6,8,10 },
        { 0,2,3,5,6,8,9,11 }, { 0,1,3,4,6,7,9,10 }, { 0,2,4,6,9,10 }, { 0,1,2,3,4,5,6,7,8,9,10,11 } };
    Settings s;
    for (int scale = 1; scale <= kNumScales28; ++scale)
        for (int key = 0; key < 12; ++key)
        {
            s.scale28 = scale; s.key = key; s.scale = (scale + key) % kNumScales;      // the old menu no longer counts
            std::set<int> found;
            for (int v = 0; v <= kPitchMax; ++v)
            {
                s.pitch[0] = v; s.lowest = 36; s.octaves = 5;
                found.insert ((stepNote (s, 0) - key + 120) % 12);
            }
            CHECK (std::vector<int> (found.begin(), found.end()) == want[scale - 1], "%s in key %d", kScales28[scale - 1].name, key);
        }
    // each of the old 12 is in the list and sounds the same
    for (int old = 0; old < kNumScales; ++old)
        for (int key = 0; key < 12; ++key)
            for (int v = 0; v <= kPitchMax; ++v)
            {
                Settings a; a.scale = old; a.key = key; a.pitch[0] = v; a.octaves = 5;
                Settings b = a; b.scale = 0; b.scale28 = kOldScaleIn28[old];
                CHECK (stepNote (a, 0) == stepNote (b, 0), "old scale %s", kScaleNames[old]);
            }
}

static void testReset()
{
    Settings s; s.reset = kJumpRatios + ratioIndex ("/8");
    expect ("H /1, V /4, reset /8", order (s, 17), { 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2 });
    s.reset = kJumpRatios + ratioIndex ("/5"); s.clock[1] = ratioIndex ("/3");
    expect ("H /1, V /3, reset /5", order (s, 11), { 1, 2, 3, 8, 5, 1, 6, 7, 8, 9, 1, 2 });
    // reset wins over a jump and a held jump at the same moment
    s = Settings(); s.reset = kJumpRatios + ratioIndex ("/7"); s.jump[0] = kJumpRatios + ratioIndex ("/7");
    CHECK (positionAt (s, 28) == Grid(), "reset after the jump");
    s.jumpLength[0] = kJumpHold;
    CHECK (positionAt (s, 28) == Grid(), "reset after a held jump");

    // Reset Now
    Settings t = gates();
    Host h; h.play (t, 1.3);                                        // step 6
    h.b.resetPressed = true;
    h.run (t, 64);
    CHECK (h.visited.back() == 1, "Reset Now: step %d", h.visited.back());
    h.play (t, 0.2, 64);
    CHECK (h.visited.back() == 2, "and on from there: %d", h.visited.back());
    h.b.resetPressed = true; h.b.jumpPressed[0] = true;
    h.run (t, 64);
    CHECK (h.visited.back() == 1, "Reset after Jump: %d", h.visited.back());
    // on step 1 already: Tie carries on, Repeat strikes again
    for (int same : { kTie, kRepeat })
    {
        Settings u = gates(); u.sameStep = same;
        Host k; k.play (u, 0.1);
        const size_t before = k.visited.size();
        k.b.resetPressed = true; k.run (u, 64);
        CHECK (k.visited.size() == before + (same == kRepeat ? 1 : 0), "reset on step 1, same step %d", same);
    }
    // while stopped or counting in it does nothing
    Host c; c.b.ppq = -2.0; c.b.playing = true; c.b.resetPressed = true; c.run (t, 64);
    CHECK (c.events.empty(), "count-in");
}

static void testChance()
{
    Settings s;
    for (int chance : { 0, 1, 25, 50, 75, 99, 100 })
    {
        s.chance[0] = chance;
        int passed = 0;
        for (long long n = 1; n <= 100000; ++n) passed += chancePasses (s, 0, n * 4) ? 1 : 0;
        CHECK (std::abs (passed / 1000.0 - chance) < 1.0, "%d%%: %d of 100000", chance, passed);
        CHECK (chancePasses (s, 1, 4), "the other axis is at 100");
    }
    // a higher chance keeps every tick a lower one let through; another seed or axis misses other ticks
    Settings low = s, high = s, seed = s;
    low.chance[0] = low.chance[1] = 40; high.chance[0] = high.chance[1] = 70; seed = low; seed.seed = 2;
    int lost = 0, seedDiffers = 0, axisDiffers = 0;
    for (long long n = 1; n <= 5000; ++n)
    {
        lost += chancePasses (low, 0, n) && ! chancePasses (high, 0, n) ? 1 : 0;
        seedDiffers += chancePasses (low, 0, n) != chancePasses (seed, 0, n) ? 1 : 0;
        axisDiffers += chancePasses (low, 0, n) != chancePasses (low, 1, n) ? 1 : 0;
    }
    CHECK (lost == 0 && seedDiffers > 1500 && axisDiffers > 1500, "%d %d %d", lost, seedDiffers, axisDiffers);
    // fixed for good: these are the ticks seed 1 lets through at 50 %. Saved projects rely on them.
    Settings half; half.chance[0] = half.chance[1] = 50;
    std::string first;
    for (int a = 0; a < 2; ++a) for (int n = 1; n <= 32; ++n) first += chancePasses (half, a, n * 4) ? '1' : '0';
    std::printf ("::notice title=engine chance::seed 1 at 50 per cent: %s\n", first.c_str());
    CHECK (first == kChancePin, "the chance pattern changed: %s", first.c_str());

    // at 0 % on both nothing moves; a missed clock does not strike the step again, even with Repeat
    Settings none = gates(); none.chance[0] = none.chance[1] = 0; none.sameStep = kRepeat;
    Host h; h.play (none, 8.0);
    CHECK (h.visited == (std::vector<int> { 1 }), "0 %%: %s", list (h.visited).c_str());
    // a half-missed pattern is the same every time Play starts, and differs from the full one
    Settings some = gates(); some.chance[0] = 60; some.seed = 5;
    Host a, b, c; a.play (some, 8.0, 512); b.play (some, 8.0, 97); c.play (gates(), 8.0);
    CHECK (a.visited == b.visited && a.visited != c.visited, "repeats");
    std::printf ("%-46s %s\n", "H /1 chance 60 (seed 5), V /4", list (std::vector<int> (a.visited.begin(), a.visited.begin() + 16)).c_str());
}

static void testPresets()
{
    std::set<std::string> names, patterns;
    for (int i = 0; i < presets::kNumPresets; ++i)
    {
        const Settings s = presets::get (i);
        names.insert (presets::name (i));
        CHECK (presets::matches (s, i), "%s matches itself", presets::name (i));
        const Settings d;
        CHECK (s.key == d.key && s.scale == d.scale && s.scale28 == d.scale28 && s.lowest == d.lowest
               && s.velocity == d.velocity && s.start == d.start, "%s touches the player's set-up", presets::name (i));
        for (int n = 0; n < 16; ++n) CHECK (s.pitch[n] >= 0 && s.pitch[n] <= kPitchMax, "%s pitch", presets::name (i));
        Host h; h.play (s, 16.0);
        std::set<int> notes;
        std::string pattern;
        for (auto& e : h.events) if (e.on) { notes.insert (e.pitch); pattern += std::to_string (e.sample) + ":" + std::to_string (e.pitch) + " "; }
        patterns.insert (pattern);
        CHECK (notes.size() >= 3 && pattern.size() > 100, "%s: %zu different notes", presets::name (i), notes.size());
        std::printf ("  preset %-18s %2zu notes used; steps:", presets::name (i), notes.size());
        Settings g = s; g.send = kSendGates;
        Host order16; order16.play (g, 16.0);
        for (size_t k = 0; k < 20 && k < order16.visited.size(); ++k) std::printf (" %d", order16.visited[k]);
        std::printf ("\n");
        Settings other = s; other.key = 3; other.scale28 = 4; other.lowest = 60; other.velocity = 1; other.start = kRestart;
        CHECK (presets::matches (other, i), "the player's set-up is not an edit");
        other.pitch[5] ^= 1;
        CHECK (! presets::matches (other, i), "a turned knob is an edit");
    }
    CHECK ((int) names.size() == presets::kNumPresets && (int) patterns.size() == presets::kNumPresets, "all different");
    CHECK (std::string (presets::name (0)) == "Init" && presets::matches (Settings(), 0), "Init is the defaults");
}

int main()
{
    testChips();
    testOrders();
    testRatios();
    testStarts();
    testNotes();
    testJumps();
    testTransport();
    testSameAsBefore();
    testScales28();
    testReset();
    testChance();
    testPresets();
    std::printf ("engine tests: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
