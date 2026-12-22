// SWITCHYARD engine: the host's song position in, notes out. Plain C++17, no JUCE, no allocation.
//
// Rules (also in the README):
//   - Time is counted in quarters of a "/1" clock, because the finest thing that happens is half of a /1.5, /2.5 or /3.5
//     clock. Every clock, direction and jump ratio is a whole number of these.
//   - A ratio /r ticks r, 2r, 3r ... clocks after the start. The first tick is one clock after the start, so step 1
//     sounds at the start.
//   - At one moment the clocks go first (using the direction at that moment), then the jumps, horizontal first, then
//     Reset.
//   - Reset (not on the module): both counters go to step 1. The clocks keep their own timing.
//   - Clock Chance (not on the module): a clock tick is let through or missed. Which ticks are missed depends only on the
//     seed, the axis and the tick's place counted from the start, so Follow song gives the same steps every time.
//   - Follow song: the start is bar 1, and wherever Play begins the position is worked out by running the counters from
//     bar 1 with the current settings. Restart: the start is where Play begins, a cycle comes round or the playhead jumps.
//   - A control changed while playing acts from the next tick; nothing is recalculated until the next start.
//   - One note sounds at a time. Its note-off comes from the note itself, so changing a control never leaves a note on.

#pragma once

#include "yard/Grid.h"
#include "yard/Scales.h"

#include <cstdint>
#include <initializer_list>

namespace yard
{
    // /1 and Divide & Conquer's 14 outputs, in quarters of a /1 clock.
    inline constexpr int kNumRatios = 15;
    inline constexpr int kRatio4[kNumRatios] = { 4, 6, 8, 10, 12, 14, 16, 20, 28, 32, 64, 128, 256, 512, 1024 };
    inline constexpr const char* kRatioNames[kNumRatios] = { "/1", "/1.5", "/2", "/2.5", "/3", "/3.5", "/4", "/5", "/7",
                                                             "/8", "/16", "/32", "/64", "/128", "/256" };
    enum { kForward = 0, kReverse = 1, kDirectionRatios = 2 };      // direction: 2.. = a ratio, half forward, half reverse
    enum { kJumpOff = 0, kJumpRatios = 1 };                         // jump: 1.. = a ratio
    enum { kJumpShort = 0, kJumpHold = 1 };
    enum { kSendNotes = 0, kSendGates = 1 };
    enum { kTie = 0, kRepeat = 1 };
    enum { kFollowSong = 0, kRestart = 1 };

    inline constexpr int kNumBases = 4;                             // what /1 equals, in quarter notes
    inline constexpr double kBaseQuarters[kNumBases] = { 1.0, 0.5, 0.25, 0.125 };
    inline constexpr int kNumLengths = 5;                           // of a /1 clock; the first is the whole step
    inline constexpr double kLengthOfClock[kNumLengths] = { 0.0, 0.75, 0.5, 0.25, 0.125 };

    inline constexpr int kNumScales = 12;
    extern const char* const kScaleNames[kNumScales];
    inline constexpr int kPitchMax = 120;                           // a step's knob: 0..120 of the range
    inline constexpr int kFirstGateNote = 36;                       // C1 (C3 = 60)

    struct Settings
    {
        int clock[2] = { 0, 6 };                    // index into kRatio4: /1 and /4
        int direction[2] = { kForward, kForward };
        int jump[2] = { kJumpOff, kJumpOff };
        int jumpLength[2] = { kJumpShort, kJumpShort };
        int pitch[16] = { 0, 15, 35, 25, 50, 35, 60, 75, 25, 50, 15, 95, 60, 85, 110, 35 };
        bool gate[16] = { true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true };
        int send = kSendNotes;
        bool inverted = false;
        int lowest = 45;                            // A1
        int octaves = 2;                            // 1..5
        int key = 9;                                // 0..11, 9 = A
        int scale = 9;                              // minor pentatonic
        int length = 0;
        int velocity = 100;
        int sameStep = kTie;
        int base = 2;                               // 1/16
        int start = kFollowSong;
        int jumpRule = kJumpAsWired;
        // added in 0.2.0: at their defaults everything plays as in 0.1.0
        int scale28 = 0;                            // 0: use `scale`; 1..28: an entry of kScales28
        int reset = 0;                              // 0: off; 1..: a ratio (as jump)
        int chance[2] = { 100, 100 };               // percent of an axis's clock ticks that get through
        int seed = 1;                               // which ticks are missed
    };

    // Does this axis's clock tick at `tick` get through?
    bool chancePasses (const Settings& s, int axis, long long tick);

    // The note a step sends, for the panel and the engine.
    int stepNote (const Settings& s, int step);

    // One moment, `tick` quarters of a clock after the start (1, 2, 3 ...). Returns true if anything was clocked or jumped.
    bool advance (Grid& grid, const Settings& s, long long tick, const bool buttonHeld[2]);
    // The position `tick` quarters of a clock after the start (step 1 at 0 and before).
    Grid positionAt (const Settings& s, long long tick);

    // What the host says at the start of an audio block.
    struct Block
    {
        bool playing = false, havePosition = false, looping = false;
        double ppq = 0.0;                           // quarter notes; bar 1 beat 1 = 0
        double bpm = 120.0;
        double sampleRate = 48000.0;
        double loopStart = 0.0, loopEnd = 0.0;
        int numSamples = 0;
        bool jumpPressed[2] = { false, false };     // Jump Now went down since the last block
        bool jumpHeld[2] = { false, false };        // Jump Now is down
        bool resetPressed = false;                  // Reset Now went down since the last block
    };

    struct Sink
    {
        virtual ~Sink() = default;
        virtual void note (int offset, bool on, int channel, int pitch, int velocity) = 0;
    };

    inline constexpr double kJumpTolerance = 0.02;  // quarter notes: a bigger surprise in the position is a playhead jump
    inline constexpr double kStartTolerance = 0.002;    // a start this little before a tick counts as on it
    inline constexpr int kHistory = 16;

    class Engine
    {
    public:
        void process (const Settings& s, const Block& block, Sink& out);
        void reset() { allOffPending = true; wasRunning = false; }  // the next block ends the note and starts afresh
        void bypass (Sink& out);                                    // ends the note now
        void allNotesOff (Sink& out) { endNote (0, out); }          // ends the note now and carries on

        bool running() const { return wasRunning; }
        bool started() const { return wasRunning && sounding; }     // false during a count-in
        int currentStep() const { return grid.step(); }
        int historyCount() const { return historySize; }
        int history (int i) const { return steps[i]; }              // oldest first
        bool noteOn() const { return voice.on; }

    private:
        struct Voice { bool on = false; int pitch = 0; double off = 0.0; };     // off < 0: until the step changes
        struct Segment { double from, to, qps; int offset, last; };

        Grid grid;
        Voice voice;
        bool wasRunning = false, allOffPending = false, sounding = false;
        double expected = 0.0, overshoot = -1.0, previousQps = 0.0;
        int previousSamples = 0;
        double origin = 0.0;                                        // where the clocks started, in quarter notes
        long long lastTick = 0;
        int base = 2;
        int steps[kHistory] = {};
        int historySize = 0;

        void endNote (int offset, Sink& out);
        void flush (double upTo, const Segment& g, Sink& out);
        void playStep (const Settings& s, double time, const Segment& g, Sink& out);
        void begin (const Settings& s, double ppq);
        void render (const Settings& s, const bool held[2], const Segment& g, Sink& out);
        static int offsetOf (double time, const Segment& g);
    };
} // namespace yard
